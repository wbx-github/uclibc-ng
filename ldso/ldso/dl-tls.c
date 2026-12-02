/*
 * Thread-local storage handling in the ELF dynamic linker.
 *
 * Copyright (C) 2005 by Steven J. Hill <sjhill@realitydiluted.com>
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. The name of the above contributors may not be
 *    used to endorse or promote products derived from this software
 *    without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE CONTRIBUTORS ``AS IS'' AND
 * ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE CONTRIBUTORS BE LIABLE
 * FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
 * DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
 * OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
 * HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
 * LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
 * OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
 * SUCH DAMAGE.
 */

#include <tls.h>
#include <dl-tls.h>
#include <ldsodefs.h>

/* ld.so includes this file, and so does libpthread/nptl/sysdeps/generic/
   dl-tls.c for static programs, mapping the _dl_ helpers to libc's.  */

#ifdef SHARED
void *(*_dl_calloc_function) (size_t __nmemb, size_t __size) = NULL;
void *(*_dl_realloc_function) (void *__ptr, size_t __size) = NULL;
void *(*_dl_memalign_function) (size_t __boundary, size_t __size) = NULL;

void (*_dl_free_function) (void *__ptr);
#endif
void *_dl_memalign (size_t __boundary, size_t __size);
struct link_map *_dl_update_slotinfo (unsigned long int req_modid,
				      size_t new_gen);

/* Round up N to the nearest multiple of P, where P is a power of 2
   --- without using libgcc division routines.  */
#define roundup_pow2(n, p) (((n) + (p) - 1) & ~((p) - 1))

#ifdef SHARED
void *
_dl_calloc (size_t __nmemb, size_t __size)
{
	void *result;
	size_t size = (__size * __nmemb);

	if (_dl_calloc_function)
		return (*_dl_calloc_function) (__nmemb, __size);

	if ((result = _dl_malloc(size)) != NULL) {
		_dl_memset(result, 0, size);
	}

	return result;
}

void *
_dl_realloc (void * __ptr, size_t __size)
{
	if (_dl_realloc_function)
		return (*_dl_realloc_function) (__ptr, __size);

	_dl_debug_early("NOT IMPLEMENTED PROPERLY!!!\n");
	return NULL;
}
#endif

/* The __tls_get_addr function has two basic forms which differ in the
   arguments.  The IA-64 form takes two parameters, the module ID and
   offset.  The form used, among others, on IA-32 takes a reference to
   a special structure which contain the same information.  The second
   form seems to be more often used (in the moment) so we default to
   it.  Users of the IA-64 form have to provide adequate definitions
   of the following macros.  */
#ifndef GET_ADDR_ARGS
# define GET_ADDR_ARGS		tls_index *ti
#endif
#ifndef GET_ADDR_MODULE
# define GET_ADDR_MODULE	ti->ti_module
#endif
#ifndef GET_ADDR_OFFSET
# define GET_ADDR_OFFSET	ti->ti_offset
#endif

#ifdef SHARED
/* Room in the static TLS block for modules dlopen loads later, which
   ld.so sets from LD_STATIC_TLS_EXTRA.  Static programs get theirs from
   libdl, see __libc_setup_tls (libc-tls.c).  */
size_t _dl_tls_static_surplus_size = __UCLIBC_DLOPEN_STATIC_TLS__;
#endif

/* Value used for dtv entries for which the allocation is delayed. */
#define TLS_DTV_UNALLOCATED	((void *) -1l)

#ifndef __ARCH_HAS_NO_LDSO__
/*
 * We are trying to perform a static TLS relocation in MAP, but it was
 * dynamically loaded.  This can only work if there is enough surplus in
 * the static TLS area already allocated for each running thread.  If this
 * object's TLS segment is too big to fit, we fail.  If it fits,
 * we set MAP->l_tls_offset and return.
 */
int
internal_function
_dl_try_allocate_static_tls (struct link_map* map)
{
	/* A thread already has the module's TLS in its own block, and
	   __tls_get_addr would keep handing that out.  Fail, as when the
	   alignment requirements are too high.  */
	if (map->l_tls_offset == FORCED_DYNAMIC_TLS_OFFSET
	    || map->l_tls_align > _dl_tls_static_align)
	{
fail:
		return -1;
	}

# ifdef TLS_TCB_AT_TP
	size_t freebytes;
	size_t n;
	size_t blsize;

	freebytes = _dl_tls_static_size - _dl_tls_static_used;
	if (freebytes < TLS_TCB_SIZE)
		goto fail;
	freebytes -= TLS_TCB_SIZE;

	blsize = map->l_tls_blocksize + map->l_tls_firstbyte_offset;
	if (freebytes < blsize)
		goto fail;

	n = (freebytes - blsize) & ~(map->l_tls_align - 1);

	size_t offset = _dl_tls_static_used + (freebytes - n
		- map->l_tls_firstbyte_offset);

	/* Atomic for __tls_get_addr, which reads it without the lock.  */
	__atomic_store_n (&map->l_tls_offset, offset, __ATOMIC_RELAXED);
	_dl_tls_static_used = offset;
# elif defined(TLS_DTV_AT_TP)
	size_t used;
	size_t check;

	size_t offset = roundup_pow2 (_dl_tls_static_used, map->l_tls_align);
	used = offset + map->l_tls_blocksize;
	check = used;

	/* dl_tls_static_used includes the TCB at the beginning. */
	if (check > _dl_tls_static_size)
		goto fail;

	__atomic_store_n (&map->l_tls_offset, offset, __ATOMIC_RELAXED);
	_dl_tls_static_used = used;
# else
#  error "Either TLS_TCB_AT_TP or TLS_DTV_AT_TP must be defined"
# endif

	/*
	 * If the object is not yet relocated we cannot initialize the
	 * static TLS region.  Delay it.
	 */
	if (((struct elf_resolve *) map)->init_flag & RELOCS_DONE)
    {
#ifdef SHARED
		/*
		 * Update the slot information data for at least the generation of
		 * the DSO we are allocating data for.
		 */
		if (__builtin_expect (THREAD_DTV()[0].counter != _dl_tls_generation, 0))
			(void) _dl_update_slotinfo (map->l_tls_modid,
						    _dl_tls_generation);
#endif
		_dl_init_static_tls (map);
	}
	else
		map->l_need_tls_init = 1;

	return 0;
}
#endif

#ifdef SHARED
/* Initialize static TLS area and DTV for current (only) thread.
   libpthread implementations should provide their own hook
   to handle all threads.  */
void
attribute_hidden __attribute_noinline__
_dl_nothread_init_static_tls (struct link_map *map)
{
# ifdef TLS_TCB_AT_TP
	void *dest = (char *) THREAD_SELF - map->l_tls_offset;
# elif defined(TLS_DTV_AT_TP)
	void *dest = (char *) THREAD_SELF + map->l_tls_offset + TLS_PRE_TCB_SIZE;
# else
#  error "Either TLS_TCB_AT_TP or TLS_DTV_AT_TP must be defined"
# endif

	/* The DTV slot is __tls_get_addr's to fill: the module's slot may lie
	   beyond this thread's DTV, which only it grows.  */

	/* Initialize the memory.  */
	_dl_memcpy(dest, map->l_tls_initimage, map->l_tls_initimage_size);
	_dl_memset((dest + map->l_tls_initimage_size), '\0',
		map->l_tls_blocksize - map->l_tls_initimage_size);
}
#endif

/* Taken from glibc/sysdeps/generic/dl-tls.c */
static void
oom (void)
{
	_dl_dprintf(2, "cannot allocate thread-local memory: ABORT\n");
	_dl_exit(127);
}

/* Make DTV, which holds dtv[-1].counter slots, big enough for module
   IDs up to MAX_MODID, and return the new one.  The caller installs it.
   MAX_MODID is one value the caller read: _dl_tls_max_dtv_idx can drop
   meanwhile when another thread runs dlclose.  */
static dtv_t *
resize_dtv (dtv_t *dtv, size_t max_modid)
{
  dtv_t *newp;
  size_t newsize = max_modid + DTV_SURPLUS;
  size_t oldsize = dtv[-1].counter;

#ifdef SHARED
  if (dtv == _dl_initial_dtv)
#else
  if (dtv - 1 == static_dtv)
#endif
    {
      /* This is the initial dtv that was allocated
	 during rtld startup using the dl-minimal.c
	 malloc instead of the real malloc.  We can't
	 free it, we have to abandon the old storage.  */

      newp = _dl_malloc ((2 + newsize) * sizeof (dtv_t));
      if (newp == NULL)
	oom ();
      _dl_memcpy (newp, &dtv[-1], (2 + oldsize) * sizeof (dtv_t));
    }
  else
    {
      newp = _dl_realloc (&dtv[-1], (2 + newsize) * sizeof (dtv_t));
      if (newp == NULL)
	oom ();
    }

  newp[0].counter = newsize;

  /* Clear the newly allocated part.  */
  _dl_memset (newp + 2 + oldsize, '\0',
	      (newsize - oldsize) * sizeof (dtv_t));

  /* Point dtv to the generation counter.  */
  return &newp[1];
}

size_t
internal_function
_dl_next_tls_modid (struct link_map *map)
{
  size_t result;

  if (__builtin_expect (_dl_tls_dtv_gaps, false))
    {
      size_t disp = 0;
      struct dtv_slotinfo_list *runp = _dl_tls_dtv_slotinfo_list;

      /* Note that this branch will never be executed during program
	 start since there are no gaps at that time.  Therefore it
	 does not matter that the dl_tls_dtv_slotinfo is not allocated
	 yet when the function is called for the first times.

	 NB: the offset +1 is due to the fact that DTV[0] is used
	 for something else.  */
      result = _dl_tls_static_nelem + 1;
      if (result <= _dl_tls_max_dtv_idx)
	do
	  {
	    while (result - disp < runp->len)
	      {
		if (runp->slotinfo[result - disp].map == NULL)
		  break;

		++result;
		_dl_assert (result <= _dl_tls_max_dtv_idx + 1);
	      }

	    if (result - disp < runp->len)
	      {
		/* Take the slot at once, or the next module of the same
		   dlopen gets it too (glibc BZ #27135).  With the
		   generation dlopen will publish, not 0 as glibc: readers
		   that see the slot before then skip it rather than take
		   the old module's block for the new one.  */
		__atomic_store_n (&runp->slotinfo[result - disp].gen,
				  _dl_tls_generation + 1, __ATOMIC_RELAXED);
		__atomic_store_n (&runp->slotinfo[result - disp].map, map,
				  __ATOMIC_RELAXED);
		break;
	      }

	    disp += runp->len;
	  }
	while ((runp = runp->next) != NULL);

      if (result > _dl_tls_max_dtv_idx)
	{
	  /* The new index must indeed be exactly one higher than the
	     previous high.  */
	  _dl_assert (result == _dl_tls_max_dtv_idx + 1);
	  /* There is no gap anymore.  */
	  _dl_tls_dtv_gaps = false;

	  goto nogaps;
	}
    }
  else
    {
      /* No gaps, allocate a new entry.  */
    nogaps:

      /* Under the TLS lock; atomic for _dl_update_slotinfo and
	 allocate_dtv, which read it without.  */
      result = _dl_tls_max_dtv_idx + 1;
      __atomic_store_n (&_dl_tls_max_dtv_idx, result, __ATOMIC_RELAXED);
    }

  return result;
}

#ifdef SHARED
/* A static program has libc-tls.c lay out its one static TLS block.  */
void
internal_function
_dl_determine_tlsoffset (void)
{
  size_t max_align = TLS_TCB_ALIGN;
  size_t freetop = 0;
  size_t freebottom = 0;

  /* The first element of the dtv slot info list is allocated.  */
  _dl_assert (_dl_tls_dtv_slotinfo_list != NULL);
  /* There is at this point only one element in the
     dl_tls_dtv_slotinfo_list list.  */
  _dl_assert (_dl_tls_dtv_slotinfo_list->next == NULL);

  struct dtv_slotinfo *slotinfo = _dl_tls_dtv_slotinfo_list->slotinfo;

  /* Determining the offset of the various parts of the static TLS
     block has several dependencies.  In addition we have to work
     around bugs in some toolchains.

     Each TLS block from the objects available at link time has a size
     and an alignment requirement.  The GNU ld computes the alignment
     requirements for the data at the positions *in the file*, though.
     I.e, it is not simply possible to allocate a block with the size
     of the TLS program header entry.  The data is layed out assuming
     that the first byte of the TLS block fulfills

       p_vaddr mod p_align == &TLS_BLOCK mod p_align

     This means we have to add artificial padding at the beginning of
     the TLS block.  These bytes are never used for the TLS data in
     this module but the first byte allocated must be aligned
     according to mod p_align == 0 so that the first byte of the TLS
     block is aligned according to p_vaddr mod p_align.  This is ugly
     and the linker can help by computing the offsets in the TLS block
     assuming the first byte of the TLS block is aligned according to
     p_align.

     The extra space which might be allocated before the first byte of
     the TLS block need not go unused.  The code below tries to use
     that memory for the next TLS block.  This can work if the total
     memory requirement for the next TLS block is smaller than the
     gap.  */

# ifdef TLS_TCB_AT_TP
  /* We simply start with zero.  */
  size_t cnt, offset = 0;

  for (cnt = 1; slotinfo[cnt].map != NULL; ++cnt)
    {
      _dl_assert (cnt < _dl_tls_dtv_slotinfo_list->len);

      size_t firstbyte = (-slotinfo[cnt].map->l_tls_firstbyte_offset
			  & (slotinfo[cnt].map->l_tls_align - 1));
      size_t off;
      max_align = MAX (max_align, slotinfo[cnt].map->l_tls_align);

      if (freebottom - freetop >= slotinfo[cnt].map->l_tls_blocksize)
	{
	  off = roundup_pow2 (freetop + slotinfo[cnt].map->l_tls_blocksize
                          - firstbyte, slotinfo[cnt].map->l_tls_align)
		+ firstbyte;
	  if (off <= freebottom)
	    {
	      freetop = off;

	      /* XXX For some architectures we perhaps should store the
		 negative offset.  */
	      slotinfo[cnt].map->l_tls_offset = off;
	      continue;
	    }
	}

      off = roundup_pow2 (offset + slotinfo[cnt].map->l_tls_blocksize
                          - firstbyte, slotinfo[cnt].map->l_tls_align)
            + firstbyte;
      if (off > offset + slotinfo[cnt].map->l_tls_blocksize
		+ (freebottom - freetop))
	{
	  freetop = offset;
	  freebottom = off - slotinfo[cnt].map->l_tls_blocksize;
	}
      offset = off;

      /* XXX For some architectures we perhaps should store the
	 negative offset.  */
      slotinfo[cnt].map->l_tls_offset = off;
    }

  _dl_tls_static_used = offset;
  _dl_tls_static_size = (roundup_pow2 (offset + _dl_tls_static_surplus_size,
				      max_align)
			    + TLS_TCB_SIZE);
# elif defined(TLS_DTV_AT_TP)
  /* The TLS blocks start right after the TCB.  */
  size_t offset = TLS_TCB_SIZE;
  size_t cnt;

  for (cnt = 1; slotinfo[cnt].map != NULL; ++cnt)
    {
      _dl_assert (cnt < _dl_tls_dtv_slotinfo_list->len);

      size_t firstbyte = (-slotinfo[cnt].map->l_tls_firstbyte_offset
			  & (slotinfo[cnt].map->l_tls_align - 1));
      size_t off;
      max_align = MAX (max_align, slotinfo[cnt].map->l_tls_align);

      if (slotinfo[cnt].map->l_tls_blocksize <= freetop - freebottom)
	{
	  off = roundup_pow2 (freebottom, slotinfo[cnt].map->l_tls_align);
	  if (off - freebottom < firstbyte)
	    off += slotinfo[cnt].map->l_tls_align;
	  if (off + slotinfo[cnt].map->l_tls_blocksize - firstbyte <= freetop)
	    {
	      slotinfo[cnt].map->l_tls_offset = off - firstbyte;
	      freebottom = (off + slotinfo[cnt].map->l_tls_blocksize
			    - firstbyte);
	      continue;
	    }
	}

      off = roundup_pow2 (offset, slotinfo[cnt].map->l_tls_align);
      if (off - offset < firstbyte)
	off += slotinfo[cnt].map->l_tls_align;

      slotinfo[cnt].map->l_tls_offset = off - firstbyte;
      if (off - firstbyte - offset > freetop - freebottom)
	{
	  freebottom = offset;
	  freetop = off - firstbyte;
	}

      offset = off + slotinfo[cnt].map->l_tls_blocksize - firstbyte;
    }

  _dl_tls_static_used = offset;
  _dl_tls_static_size = roundup_pow2 (offset + _dl_tls_static_surplus_size,
                                      TLS_TCB_ALIGN);
# else
#  error "Either TLS_TCB_AT_TP or TLS_DTV_AT_TP must be defined"
# endif
  _dl_tls_static_start = _dl_tls_static_used;

  /* The alignment requirement for the static TLS block.  */
  _dl_tls_static_align = max_align;
}
#endif


static void *
internal_function
allocate_dtv (void *result)
{
  dtv_t *dtv;
  size_t dtv_length;

  /* We allocate a few more elements in the dtv than are needed for the
     initial set of modules.  This should avoid in most cases expansions
     of the dtv.  */
  dtv_length = __atomic_load_n (&_dl_tls_max_dtv_idx, __ATOMIC_RELAXED)
	       + DTV_SURPLUS;
  dtv = _dl_calloc (dtv_length + 2, sizeof (dtv_t));
  if (dtv != NULL)
    {
      /* This is the initial length of the dtv.  */
      dtv[0].counter = dtv_length;

      /* The rest of the dtv (including the generation counter) is
	 Initialize with zero to indicate nothing there.  */

      /* Add the dtv to the thread data structures.  */
      INSTALL_DTV (result, dtv);
    }
  else
    result = NULL;

  return result;
}

#ifdef SHARED
/* Get size and alignment requirements of the static TLS block.  Static
   programs have it in libc-tls.c.  */
void
internal_function
_dl_get_tls_static_info (size_t *sizep, size_t *alignp)
{
  *sizep = _dl_tls_static_size;
  *alignp = _dl_tls_static_align;
}
#endif

#ifdef SHARED
/* NPTL hands _dl_allocate_tls the new thread's memory; only ld.so asks
   for the main thread's block.  */
void *
internal_function
_dl_allocate_tls_storage (void)
{
  void *result;
  size_t size = _dl_tls_static_size;

# if defined(TLS_DTV_AT_TP)
  /* Memory layout is:
     [ TLS_PRE_TCB_SIZE ] [ TLS_TCB_SIZE ] [ TLS blocks ]
			  ^ This should be returned.  */
  size += (TLS_PRE_TCB_SIZE + _dl_tls_static_align - 1)
	  & ~(_dl_tls_static_align - 1);
# endif

  /* Allocate a correctly aligned chunk of memory.  */
  result = _dl_memalign (_dl_tls_static_align, size);
  if (__builtin_expect (result != NULL, 1))
    {
      /* Allocate the DTV.  */
      void *allocated = result;

# ifdef TLS_TCB_AT_TP
      /* The TCB follows the TLS blocks.  */
      result = (char *) result + size - TLS_TCB_SIZE;

      /* Clear the TCB data structure.  We can't ask the caller (i.e.
	 libpthread) to do it, because we will initialize the DTV et al.  */
      _dl_memset (result, '\0', TLS_TCB_SIZE);
# elif defined(TLS_DTV_AT_TP)
      result = (char *) result + size - _dl_tls_static_size;

      /* Clear the TCB data structure and TLS_PRE_TCB_SIZE bytes before it.
	 We can't ask the caller (i.e. libpthread) to do it, because we will
	 initialize the DTV et al.  */
      _dl_memset ((char *) result - TLS_PRE_TCB_SIZE, '\0',
	      TLS_PRE_TCB_SIZE + TLS_TCB_SIZE);
# endif

      result = allocate_dtv (result);
      if (result == NULL)
	_dl_free (allocated);
    }

  return result;
}
#endif

void *
internal_function
_dl_allocate_tls_init (void *result)
{
  if (result == NULL)
    /* The memory allocation failed.  */
    return NULL;

  dtv_t *dtv = GET_DTV (result);
  struct dtv_slotinfo_list *listp;
  size_t total = 0;
  size_t maxgen = 0;
  void (*lock) (int) = _dl_tls_lock_get ();

  /* Under the TLS lock: dlopen must not hand out a module ID, add to the
     slotinfo list or place a module in the static block meanwhile.  */
  if (lock)
    lock (1);

  /* A DTV from the stack cache, or one allocated before the lock was
     taken, can be shorter than the module IDs in use now.  */
  if (dtv[-1].counter < _dl_tls_max_dtv_idx)
    {
      dtv = resize_dtv (dtv, _dl_tls_max_dtv_idx);
      INSTALL_DTV (result, &dtv[-1]);
    }

  /* We have to prepare the dtv for all currently loaded modules using
     TLS.  For those which are dynamically loaded we add the values
     indicating deferred allocation.  */
  listp = _dl_tls_dtv_slotinfo_list;
  while (1)
    {
      size_t cnt;

      for (cnt = total == 0 ? 1 : 0; cnt < listp->len; ++cnt)
	{
	  struct link_map *map;
	  void *dest;

	  /* Check for the total number of used slots.  */
	  if (total + cnt > _dl_tls_max_dtv_idx)
	    break;

	  map = listp->slotinfo[cnt].map;
	  if (map == NULL)
	    /* Unused entry.  */
	    continue;

	  /* Keep track of the maximum generation number.  This might
	     not be the generation counter.  */
	  maxgen = MAX (maxgen, listp->slotinfo[cnt].gen);

	  if (map->l_tls_offset == NO_TLS_OFFSET
	      || map->l_tls_offset == FORCED_DYNAMIC_TLS_OFFSET)
	    {
	      /* For dynamically loaded modules we simply store
		 the value indicating deferred allocation.  */
	      dtv[map->l_tls_modid].pointer.val = TLS_DTV_UNALLOCATED;
	      dtv[map->l_tls_modid].pointer.is_static = false;
	      continue;
	    }

	  _dl_assert (map->l_tls_modid == total + cnt);
	  _dl_assert (map->l_tls_blocksize >= map->l_tls_initimage_size);
# ifdef TLS_TCB_AT_TP
	  _dl_assert ((size_t) map->l_tls_offset >= map->l_tls_blocksize);
	  dest = (char *) result - map->l_tls_offset;
# elif defined(TLS_DTV_AT_TP)
	  dest = (char *) result + map->l_tls_offset;
# else
#  error "Either TLS_TCB_AT_TP or TLS_DTV_AT_TP must be defined"
# endif

	  /* Copy the initialization image and clear the BSS part.  */
	  dtv[map->l_tls_modid].pointer.val = dest;
	  dtv[map->l_tls_modid].pointer.is_static = true;
	  _dl_memcpy(dest, map->l_tls_initimage, map->l_tls_initimage_size);
	  _dl_memset((dest + map->l_tls_initimage_size), '\0',
		  map->l_tls_blocksize - map->l_tls_initimage_size);

	}

      total += cnt;
      if (total > _dl_tls_max_dtv_idx)
	break;

      /* A failed dlopen may leave module IDs behind that never got a
	 slot.  */
      listp = listp->next;
      if (listp == NULL)
	break;
    }

  /* The DTV version is up-to-date now.  */
  dtv[0].counter = maxgen;

  if (lock)
    lock (0);

  return result;
}

void *
internal_function
_dl_allocate_tls (void *mem)
{
#ifdef SHARED
  return _dl_allocate_tls_init (mem == NULL
				? _dl_allocate_tls_storage ()
				: allocate_dtv (mem));
#else
  return _dl_allocate_tls_init (allocate_dtv (mem));
#endif
}

void
internal_function
_dl_deallocate_tls (void *tcb, bool dealloc_tcb)
{
  dtv_t *dtv = GET_DTV (tcb);
  size_t cnt;

  /* We need to free the memory allocated for non-static TLS.  */
  for (cnt = 0; cnt < dtv[-1].counter; ++cnt)
    if (! dtv[1 + cnt].pointer.is_static
	&& dtv[1 + cnt].pointer.val != TLS_DTV_UNALLOCATED)
      _dl_free (dtv[1 + cnt].pointer.val);

  /* The array starts with dtv[-1].  */
#ifdef SHARED
  if (dtv != _dl_initial_dtv)
#else
  if (dtv - 1 != static_dtv)
#endif
    _dl_free (dtv - 1);

  if (dealloc_tcb)
    {
# ifdef TLS_TCB_AT_TP
      /* The TCB follows the TLS blocks.  Back up to free the whole block.  */
      tcb -= _dl_tls_static_size - TLS_TCB_SIZE;
# elif defined(TLS_DTV_AT_TP)
      /* Back up the TLS_PRE_TCB_SIZE bytes.  */
      tcb -= (TLS_PRE_TCB_SIZE + _dl_tls_static_align - 1)
	     & ~(_dl_tls_static_align - 1);
# endif
      _dl_free (tcb);
    }
}

#ifdef SHARED
/* What follows serves the general and local dynamic TLS models, which a
   static program does not use: the linker turns its accesses into
   offsets from the thread pointer.  */
static void *
allocate_and_init (struct link_map *map)
{
	void *newp;

	newp = _dl_memalign (map->l_tls_align, map->l_tls_blocksize);
	if (newp == NULL)
		oom ();

	/* Initialize the memory.  */
	_dl_memcpy (newp, map->l_tls_initimage, map->l_tls_initimage_size);
	_dl_memset ((newp + map->l_tls_initimage_size), '\0',
		map->l_tls_blocksize - map->l_tls_initimage_size);

	return newp;
}

struct link_map *
_dl_update_slotinfo (unsigned long int req_modid, size_t new_gen)
{
  struct link_map *the_map = NULL;
  dtv_t *dtv = THREAD_DTV ();

  /* Bring this thread's DTV up to generation NEW_GEN, as glibc does:
     the caller read it with acquire, or holds the TLS lock, so the
     slotinfo entries up to it are visible.  Entries of later
     generations may be half written; they are left alone, and a later
     call picks them up.  dlopen and dlclose may run meanwhile, so
     _dl_tls_max_dtv_idx is read once, and module IDs beyond it are
     ignored.  */
  _dl_debug_early ("Updating slotinfo for module %d\n", req_modid);

  if (dtv[0].counter < new_gen)
    {
      struct dtv_slotinfo_list *listp = _dl_tls_dtv_slotinfo_list;
      size_t max_modid = __atomic_load_n (&_dl_tls_max_dtv_idx,
					  __ATOMIC_RELAXED);
      size_t total = 0;

      _dl_assert (max_modid >= req_modid);

      do
	{
	  size_t cnt;

	  for (cnt = total == 0 ? 1 : 0; cnt < listp->len; ++cnt)
	    {
	      size_t modid = total + cnt;

	      if (modid > max_modid)
		break;

	      size_t gen = __atomic_load_n (&listp->slotinfo[cnt].gen,
					    __ATOMIC_RELAXED);

	      /* Younger than what we update to: may be incomplete.  */
	      if (gen > new_gen)
		continue;

	      /* Already in this thread's DTV.  */
	      if (gen <= dtv[0].counter)
		continue;

	      /* If there is no map this means the entry is empty.  The ID
		 comes from the slot, not from the map, which a dlclose in
		 another thread may be freeing.  */
	      struct link_map *map
		= __atomic_load_n (&listp->slotinfo[cnt].map,
				   __ATOMIC_RELAXED);

	      /* Check whether the current dtv array is large enough.  */
	      if (dtv[-1].counter < modid)
		{
		  /* Nothing to free in a slot the DTV does not have.  */
		  if (map == NULL)
		    continue;

		  dtv = resize_dtv (dtv, max_modid);
		  _dl_assert (modid <= dtv[-1].counter);

		  /* Install this new dtv in the thread data
		     structures.  */
		  INSTALL_NEW_DTV (dtv);
		}

	      /* If there is currently memory allocate for this
		 dtv entry free it.  */
	      /* XXX Ideally we will at some point create a memory
		 pool.  */
	      if (! dtv[modid].pointer.is_static
		  && dtv[modid].pointer.val != TLS_DTV_UNALLOCATED)
		/* Note that free is called for NULL is well.  We
		   deallocate even if it is this dtv entry we are
		   supposed to load.  The reason is that we call
		   memalign and not malloc.  */
		_dl_free (dtv[modid].pointer.val);

	      /* This module is loaded dynamically- We defer memory
		 allocation.  */
	      dtv[modid].pointer.is_static = false;
	      dtv[modid].pointer.val = TLS_DTV_UNALLOCATED;

	      if (modid == req_modid)
		the_map = map;
	    }

	  total += listp->len;
	  if (total > max_modid)
	    break;

	  /* Linked in by _dl_add_to_slotinfo only once set up.  */
	  listp = __atomic_load_n (&listp->next, __ATOMIC_ACQUIRE);
	}
      while (listp != NULL);

      /* This will be the new maximum generation counter.  */
      dtv[0].counter = new_gen;
    }

  return the_map;
}


/* This thread's copy of the TLS of MAP, which is in the static block.  */
static void *
static_tls_block (struct link_map *map)
{
# ifdef TLS_TCB_AT_TP
	return (char *) THREAD_SELF - map->l_tls_offset;
# elif defined(TLS_DTV_AT_TP)
	return (char *) THREAD_SELF + map->l_tls_offset + TLS_PRE_TCB_SIZE;
# else
#  error "Either TLS_TCB_AT_TP or TLS_DTV_AT_TP must be defined"
# endif
}

/* The generic dynamic and local dynamic model cannot be used in
   statically linked applications.  */
void *
__tls_get_addr (GET_ADDR_ARGS)
{
  dtv_t *dtv = THREAD_DTV ();
  struct link_map *the_map = NULL;
  void *p;

  /* Relaxed is enough to notice that the DTV is behind: the code that
     reaches this module is synchronized with the dlopen that loaded it.
     Bringing the DTV up to date needs the acquire load, which pairs with
     the release store in dlopen and dlclose and so makes the slotinfo
     entries up to that generation visible.  */
  if (__builtin_expect (dtv[0].counter
			!= __atomic_load_n (&_dl_tls_generation,
					    __ATOMIC_RELAXED), 0))
    {
      size_t gen = __atomic_load_n (&_dl_tls_generation, __ATOMIC_ACQUIRE);

      the_map = _dl_update_slotinfo (GET_ADDR_MODULE, gen);
      dtv = THREAD_DTV ();
    }

  p = dtv[GET_ADDR_MODULE].pointer.val;

  if (__builtin_expect (p == TLS_DTV_UNALLOCATED, 0))
    {
      /* The allocation was deferred.  Do it now.  */
      if (the_map == NULL)
	{
	  /* Find the link map for this module.  */
	  size_t idx = GET_ADDR_MODULE;
	  struct dtv_slotinfo_list *listp = _dl_tls_dtv_slotinfo_list;

	  while (idx >= listp->len)
	    {
	      idx -= listp->len;
	      listp = __atomic_load_n (&listp->next, __ATOMIC_ACQUIRE);
	    }

	  the_map = __atomic_load_n (&listp->slotinfo[idx].map,
				     __ATOMIC_RELAXED);
	}

      /* Where the module's TLS lives is decided under the TLS lock, as
	 dlopen may be moving it into the static block right now.  Only
	 FORCED_DYNAMIC_TLS_OFFSET is final and can be taken without it.  */
      if (__atomic_load_n (&the_map->l_tls_offset, __ATOMIC_RELAXED)
	  != FORCED_DYNAMIC_TLS_OFFSET)
	{
	  void (*lock) (int) = _dl_tls_lock_get ();

	  if (lock)
	    lock (1);
	  /* From here on this module's TLS stays where this thread gets
	     it; a later static TLS relocation against it fails.  */
	  if (the_map->l_tls_offset == NO_TLS_OFFSET)
	    __atomic_store_n (&the_map->l_tls_offset,
			      FORCED_DYNAMIC_TLS_OFFSET, __ATOMIC_RELAXED);
	  else if (the_map->l_tls_offset != FORCED_DYNAMIC_TLS_OFFSET)
	    {
	      /* dlopen put the module into the static TLS block and, as
		 it no longer holds the lock, has initialized it.  */
	      p = static_tls_block (the_map);
	      if (lock)
		lock (0);
	      dtv[GET_ADDR_MODULE].pointer.is_static = true;
	      dtv[GET_ADDR_MODULE].pointer.val = p;
	      return (char *) p + GET_ADDR_OFFSET;
	    }
	  if (lock)
	    lock (0);
	}

      p = allocate_and_init (the_map);
      dtv[GET_ADDR_MODULE].pointer.is_static = false;
      dtv[GET_ADDR_MODULE].pointer.val = p;
    }

  return (char *) p + GET_ADDR_OFFSET;
}

/* Like __tls_get_addr but never allocates and returns NULL when the
   calling thread has not yet touched MAP's TLS block.  Mirrors glibc's
   dl_tls_get_addr_soft and feeds dl_phdr_info::dlpi_tls_data without
   side effects, so callers (libsanitizer, valgrind, profilers) can
   observe per-thread TLS state without forcing lazy allocation.  */
void *
_dl_tls_get_addr_soft (struct link_map *map)
{
  dtv_t *dtv;
  void *p;

  if (map->l_tls_modid == 0)
    return NULL;

  dtv = THREAD_DTV ();
#if defined(__microblaze__)
  /* microblaze keeps the thread pointer in r21, a non-reserved GPR, so when
     the unwinder calls dl_iterate_phdr THREAD_DTV() can return a bogus
     pointer.  Reject anything that does not look like a real (high, aligned)
     DTV.  Not foolproof: an aligned scratch value above 0x10000 still slips
     through.  Other targets use a reserved thread pointer; the NULL check
     suffices there.  */
  if (dtv == NULL || (uintptr_t) dtv < 0x10000
      || ((uintptr_t) dtv & (__alignof__ (dtv_t) - 1)) != 0)
    return NULL;
#else
  if (dtv == NULL)
    return NULL;
#endif
  if (map->l_tls_modid > (size_t) dtv[-1].counter)
    return NULL;

  /* The DTV entry is this module's only if its slot names the module
     with a generation the DTV has reached.  Otherwise the entry may
     still be what the thread had for an earlier module with the same
     ID, also with a current DTV: dlopen takes a freed ID before it
     publishes the module, and a thread that updates meanwhile skips
     the slot.  */
  {
    size_t idx = map->l_tls_modid;
    struct dtv_slotinfo_list *listp
      = __atomic_load_n (&_dl_tls_dtv_slotinfo_list, __ATOMIC_ACQUIRE);

    while (listp != NULL && idx >= listp->len)
      {
	idx -= listp->len;
	listp = __atomic_load_n (&listp->next, __ATOMIC_ACQUIRE);
      }
    /* Not entered yet: dlopen is still loading it.  */
    if (listp == NULL
	|| __atomic_load_n (&listp->slotinfo[idx].map, __ATOMIC_RELAXED) != map
	|| dtv[0].counter < __atomic_load_n (&listp->slotinfo[idx].gen,
					     __ATOMIC_ACQUIRE))
      return NULL;
  }

  p = dtv[map->l_tls_modid].pointer.val;
  if (p == TLS_DTV_UNALLOCATED)
    return NULL;

  return p;
}
#endif

void
_dl_add_to_slotinfo (struct link_map  *l)
{
  /* Now that we know the object is loaded successfully add
     modules containing TLS data to the dtv info table.  We
     might have to increase its size.  */
  struct dtv_slotinfo_list *listp;
  struct dtv_slotinfo_list *prevp;
  size_t idx = l->l_tls_modid;

  _dl_debug_early("Adding to slotinfo for %s\n", l->l_name);

  /* Find the place in the dtv slotinfo list.  dlopen adds its modules
     in dependency order, not in the order of their IDs, so the list
     may have to grow by more than one element.  */
  listp = _dl_tls_dtv_slotinfo_list;
  for (;;)
    {
      /* Does it fit in the array of this list element?  */
      if (idx < listp->len)
	break;
      idx -= listp->len;
      prevp = listp;
      listp = listp->next;
      if (listp != NULL)
	continue;

      listp = (struct dtv_slotinfo_list *)
	_dl_malloc (sizeof (struct dtv_slotinfo_list)
		+ TLS_SLOTINFO_SURPLUS * sizeof (struct dtv_slotinfo));
      if (listp == NULL)
	{
	  /* We ran out of memory.  We will simply fail this
	     call but don't undo anything we did so far.  The
	     application will crash or be terminated anyway very
	     soon.  */

	  _dl_dprintf(2, "cannot create TLS data structures: ABORT\n");
	  _dl_exit (127);
	}

      listp->len = TLS_SLOTINFO_SURPLUS;
      listp->next = NULL;
      _dl_memset (listp->slotinfo, '\0',
	      TLS_SLOTINFO_SURPLUS * sizeof (struct dtv_slotinfo));

      /* Only now that it is set up, for readers that walk the list
	 without the TLS lock.  */
      __atomic_store_n (&prevp->next, listp, __ATOMIC_RELEASE);
    }

  /* Add the information into the slotinfo data structure, for the
     generation dlopen publishes once all its modules are in.  */
  __atomic_store_n (&listp->slotinfo[idx].map, l, __ATOMIC_RELAXED);
  __atomic_store_n (&listp->slotinfo[idx].gen, _dl_tls_generation + 1,
		    __ATOMIC_RELAXED);
}

#ifdef SHARED
/* Taken from glibc/elf/rtld.c */
static bool tls_init_tp_called;

rtld_hidden_proto(_dl_initial_error_catch_tsd)
/* _dl_error_catch_tsd points to this for the single-threaded case.
   It's reset by the thread library for multithreaded programs.  */
void ** __attribute__ ((const))
_dl_initial_error_catch_tsd (void)
{
	static
#if 0 /* def ARCH_NEEDS_BOOTSTRAP_RELOCS */
		/* If we have to do bootstrap relocs anyway we might as well */
		__thread
# endif
		void *__tsd_data;
	return &__tsd_data;
}

void*
internal_function
init_tls (void);

rtld_hidden_proto(init_tls)
void *
internal_function
init_tls (void)
{
	/* Number of elements in the static TLS block.  */
	_dl_tls_static_nelem = _dl_tls_max_dtv_idx;

	/* Do not do this twice.  The audit interface might have required
	   the DTV interfaces to be set up early.  */
	if (_dl_initial_dtv != NULL)
		return NULL;

	/* Allocate the array which contains the information about the
	   dtv slots.  We allocate a few entries more than needed to
	   avoid the need for reallocation.  */
	size_t nelem = _dl_tls_max_dtv_idx + 1 + TLS_SLOTINFO_SURPLUS;

	/* Allocate.  */
	_dl_assert (_dl_tls_dtv_slotinfo_list == NULL);
	_dl_tls_dtv_slotinfo_list = (struct dtv_slotinfo_list *)
		_dl_calloc (sizeof (struct dtv_slotinfo_list)
			+ nelem * sizeof (struct dtv_slotinfo), 1);
	/* No need to check the return value.  If memory allocation failed
	   the program would have been terminated.  */

	struct dtv_slotinfo *slotinfo = _dl_tls_dtv_slotinfo_list->slotinfo;
	_dl_tls_dtv_slotinfo_list->len = nelem;
	_dl_tls_dtv_slotinfo_list->next = NULL;

	/* Fill in the information from the loaded modules.  No namespace
	   but the base one can be filled at this time.  */
	int i = 0;
	struct link_map *l;
	for (l =  (struct link_map *) _dl_loaded_modules; l != NULL; l = l->l_next)
		if (l->l_tls_blocksize != 0)
		{
			/* This is a module with TLS data.  Store the map reference.
			   The generation counter is zero.  */

			/* Skeep slot[0]: it will be never used */
			slotinfo[++i].map = l;
			((struct elf_resolve *) l)->init_flag |= DL_TLS_SLOTINFO;
		}
	_dl_assert (i == _dl_tls_max_dtv_idx);

	/* Compute the TLS offsets for the various blocks.  */
	_dl_determine_tlsoffset ();

	/* Construct the static TLS block and the dtv for the initial
	   thread.  For some platforms this will include allocating memory
	   for the thread descriptor.  The memory for the TLS block will
	   never be freed.  It should be allocated accordingly.  The dtv
	   array can be changed if dynamic loading requires it.  */
	void *tcbp = _dl_allocate_tls_storage ();
	if (tcbp == NULL) {
		_dl_debug_early("\ncannot allocate TLS data structures for initial thread");
		_dl_exit(30);
	}

	/* Store for detection of the special case by __tls_get_addr
	   so it knows not to pass this dtv to the normal realloc.  */
	_dl_initial_dtv = GET_DTV (tcbp);

	/* And finally install it for the main thread.  If ld.so itself uses
	   TLS we know the thread pointer was initialized earlier.  */
	const char *lossage = (char *)TLS_INIT_TP (tcbp, USE___THREAD);
	if(__builtin_expect (lossage != NULL, 0)) {
		_dl_debug_early("cannot set up thread-local storage: %s\n", lossage);
		_dl_exit(30);
	}
	tls_init_tp_called = true;

	return tcbp;
}
rtld_hidden_def (init_tls)
#endif

