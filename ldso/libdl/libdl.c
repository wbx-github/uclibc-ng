/*
 * Program to load an ELF binary on a linux system, and run it
 * after resolving ELF shared library symbols
 *
 * Copyright (C) 2000-2006 by Erik Andersen <andersen@uclibc.org>
 * Copyright (c) 1994-2000 Eric Youngdale, Peter MacDonald,
 *				David Engel, Hongjiu Lu and Mitch D'Souza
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


/* When libdl is linked in statically into libc.a, we need to replace
 * these symbols that otherwise would have been loaded in from ldso.
 * This must be before including ldso.h */
#ifndef SHARED
#define _dl_malloc malloc
#define _dl_free free
#endif

#include <sys/mman.h>
#include <ldso.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <bits/uClibc_mutex.h>
#include "internal/dl_malloc.h"
#include "internal/fork_hooks.h"

/* In dl-iterate-phdr.c.  */
extern void _dl_iterate_phdr_lock_hook(int) attribute_hidden;

#ifdef __UCLIBC_HAS_TLS__
#include <tls.h>
#endif

#if defined(USE_TLS) && USE_TLS
#include <ldsodefs.h>
#include <dl-tls.h>
extern void _dl_add_to_slotinfo(struct link_map  *l);
#endif

#include <stdarg.h>
#include <unistd.h>
/* dlopen and dlclose print under the TLS lock, which a cancellation
   would leave taken: write without a cancellation point, and without
   stdio, which a static program may not have.  Like ld.so's _dl_dprintf,
   only %s, %d, %i, %x and %p; %x takes an unsigned long, as with ld.so,
   for the addresses the loader code passes.  */
struct dl_nc_out {
	int fd;
	unsigned int len;
	char buf[128];
};

static void dl_nc_put(struct dl_nc_out *o, const char *s, size_t n)
{
	while (n > 0) {
		size_t k = sizeof(o->buf) - o->len;

		if (k > n)
			k = n;
		memcpy(o->buf + o->len, s, k);
		o->len += k;
		s += k;
		n -= k;
		if (o->len == sizeof(o->buf)) {
			__write_nocancel(o->fd, o->buf, o->len);
			o->len = 0;
		}
	}
}

static void __attribute__ ((unused))
dl_nc_dprintf(int fd, const char *fmt, ...)
{
	struct dl_nc_out o;
	va_list ap;
	char num[24], *p;
	long int v;
	unsigned long u;

	o.fd = fd;
	o.len = 0;
	va_start(ap, fmt);
	for (; *fmt; ++fmt) {
		if (*fmt != '%' || !fmt[1]) {
			dl_nc_put(&o, fmt, 1);
			continue;
		}
		switch (*++fmt) {
		case 's':
			p = va_arg(ap, char *);
			if (!p)
				p = "(null)";
			dl_nc_put(&o, p, strlen(p));
			continue;
		case 'd':
		case 'i':
		case 'x':
		case 'p':
			break;
		default:
			dl_nc_put(&o, fmt - 1, 2);
			continue;
		}
		p = num + sizeof(num);
		if (*fmt == 'x' || *fmt == 'p') {
			if (*fmt == 'p')
				u = (unsigned long) va_arg(ap, void *);
			else
				u = va_arg(ap, unsigned long);
			do {
				*--p = "0123456789abcdef"[u & 0xf];
				u >>= 4;
			} while (u);
			*--p = 'x';
			*--p = '0';
		} else {
			v = va_arg(ap, int);
			u = v < 0 ? -(unsigned long) v : (unsigned long) v;
			do {
				*--p = '0' + u % 10;
				u /= 10;
			} while (u);
			if (v < 0)
				*--p = '-';
		}
		dl_nc_put(&o, p, num + sizeof(num) - p);
	}
	va_end(ap);
	if (o.len)
		__write_nocancel(fd, o.buf, o.len);
}

/* TODO: get rid of global lock and use more finegrained locking, or
 * perhaps RCU for the global structures */
__UCLIBC_MUTEX_STATIC(_dl_mutex, PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP);

#ifdef __UCLIBC_HAS_THREADS_NATIVE__
/* For fork, see fork_hooks.h: only reset in the child.  */
static void dl_mutex_fork(enum fork_hook_op op)
{
	if (op == FORK_HOOK_RESET)
		__UCLIBC_MUTEX_INIT_VAR(_dl_mutex);
}
void (*const _dl_mutex_fork) (enum fork_hook_op) attribute_hidden
	= dl_mutex_fork;
#endif

/* The TLS bookkeeping has a lock of its own, which, unlike _dl_mutex, is
   not held over constructors and destructors.  */
#if defined(USE_TLS) && USE_TLS
# define dl_tls_lock()		_dl_tls_lock_hook (1)
# define dl_tls_unlock()	_dl_tls_lock_hook (0)
#else
# define dl_tls_lock()		do { } while (0)
# define dl_tls_unlock()	do { } while (0)
#endif

#ifdef SHARED
/* Link the local scope of a module into the global scope, unless it is
   in already.  dlclose unlinks it when it unloads the module.  */
static void dl_link_scope(struct elf_resolve *t)
{
	struct r_scope_elem *ls;

	if (t == _dl_loaded_modules || t->symbol_scope.r_nlist == 0)
		return;
	for (ls = &_dl_loaded_modules->symbol_scope; ls->next; ls = ls->next)
		if (ls->next == &t->symbol_scope)
			return;
	ls->next = &t->symbol_scope;
}
#endif

/* RTLD_NODELETE, from dlopen's flags or DF_1_NODELETE, keeps a module
   loaded by one more reference, and the modules it needs, its local
   scope, with it; the scope goes into the global one, so that it stays
   there when the module that brought it in is unloaded.  It is taken
   once dlopen succeeds, so that a failed dlopen still unloads the
   module.  */
static void dl_hold_nodelete(struct dyn_elf *handle)
{
	unsigned int i, k;

	for (i = 0; i < handle->init_fini.nlist; i++) {
		struct elf_resolve *t = handle->init_fini.init_fini[i];

		if ((t->rtld_flags & RTLD_NODELETE)
		    && !(t->init_flag & DL_NODELETE_HELD)) {
			t->init_flag |= DL_NODELETE_HELD;
			if (t->symbol_scope.r_nlist == 0)
				t->usage_count++;
			for (k = 0; k < t->symbol_scope.r_nlist; k++)
				t->symbol_scope.r_list[k]->usage_count++;
#ifdef SHARED
			dl_link_scope(t);
#endif
		}
	}
}

/* dlopen adds modules to the list that dl_iterate_phdr walks, and a
   failed one takes them off again: under the lock of dl_iterate_phdr
   too, taken before the TLS lock as in dlclose, since a callback may
   need the TLS lock for a variable of its own.  */
#define dl_load_lock()		do { _dl_iterate_phdr_lock_hook (1); dl_tls_lock (); } while (0)
#define dl_load_unlock()	do { dl_tls_unlock (); _dl_iterate_phdr_lock_hook (0); } while (0)

/* The cache is mapped and unmapped under the TLS lock, which fork
   takes, so that a child does not inherit _dl_cache_addr pointing to a
   mapping that is gone.  */
static void dl_map_cache(void)
{
	dl_tls_lock();
	_dl_map_cache();
	dl_tls_unlock();
}

static void dl_unmap_cache(void)
{
	dl_tls_lock();
	_dl_unmap_cache();
	dl_tls_unlock();
}

#ifdef SHARED
# if defined(USE_TLS) && USE_TLS
extern struct link_map *_dl_update_slotinfo(unsigned long int req_modid,
					    size_t new_gen);
# endif

/* When libdl is loaded as a shared library, we need to load in
 * and use a pile of symbols from ldso... */
#include <dl-elf.h>
extern int _dl_errno;
extern struct dyn_elf *_dl_symbol_tables;
extern struct dyn_elf *_dl_handles;
extern struct elf_resolve *_dl_loaded_modules;
extern void _dl_free (void *__ptr);
extern struct r_debug *_dl_debug_addr;
extern unsigned long _dl_error_number;
extern void *(*_dl_malloc_function)(size_t);
extern void (*_dl_free_function) (void *p);
#ifdef SHARED
extern void *(*_dl_realloc_function) (void *, size_t);
extern void *(*_dl_memalign_function) (size_t, size_t);
#endif
extern void _dl_run_init_array(struct elf_resolve *);
extern void _dl_run_fini_array(struct elf_resolve *);
#ifdef __LDSO_CACHE_SUPPORT__
int _dl_map_cache(void);
int _dl_unmap_cache(void);
#endif
#ifdef __mips__
extern void _dl_perform_mips_global_got_relocations(struct elf_resolve *tpnt, int lazy);
#endif
#ifdef __SUPPORT_LD_DEBUG__
extern char *_dl_debug;
#endif

#else /* !SHARED */

/* When libdl is linked as a static library, we need to replace all
 * the symbols that otherwise would have been loaded in from ldso... */

#ifdef __SUPPORT_LD_DEBUG__
char *_dl_debug  = NULL;
char *_dl_debug_symbols   = NULL;
char *_dl_debug_move      = NULL;
char *_dl_debug_reloc     = NULL;
char *_dl_debug_detail    = NULL;
char *_dl_debug_nofixups  = NULL;
char *_dl_debug_bindings  = NULL;
int   _dl_debug_file      = 2;
#endif
const char *_dl_progname       = "";        /* Program name */
void *(*_dl_malloc_function)(size_t);
void (*_dl_free_function) (void *p);
#ifdef __LDSO_LD_LIBRARY_PATH__
char *_dl_library_path         = NULL;         /* Where we look for libraries */
#endif
int _dl_errno                  = 0;         /* We can't use the real errno in ldso */
/* _dl_pagesize is provided by dl-support.c (always co-linked from libc.a) */
/* This global variable is also to communicate with debuggers such as gdb. */
struct r_debug *_dl_debug_addr = NULL;

/* The loader's code below prints its errors with _dl_dprintf, which
   outside ld.so is stdio's dprintf.  */
#undef _dl_dprintf
#define _dl_dprintf dl_nc_dprintf
#include "../ldso/dl-array.c"
#include "../ldso/dl-debug.c"

# if defined(USE_TLS) && USE_TLS
/*
 * Room preallocated in the static TLS area when a static program links
 * dlopen, see __libc_setup_tls (libc-tls.c).  It runs before setuid and
 * setgid programs are told apart, so it asks the kernel itself.
 */
#include <stdlib.h>
#include <unistd.h>
/* Not getenv: that goes through strlen and strncmp, and this runs
   before the thread pointer, where a stack protector would read its
   canary from a TCB that is not there yet.  The file is built without
   one, so everything it calls has to be built without one too.  */
static const char *early_getenv (const char *name)
{
	size_t len = 0;
	char **e;

	while (name[len] != '\0')
		len++;
	for (e = __environ; e != NULL && *e != NULL; e++) {
		size_t i;

		for (i = 0; i < len && (*e)[i] == name[i]; i++)
			;
		if (i == len && (*e)[i] == '=')
			return *e + len + 1;
	}
	return NULL;
}

static size_t static_tls_surplus (void)
{
	if (getuid() != geteuid() || getgid() != getegid())
		return _dl_static_tls_surplus(NULL);
	return _dl_static_tls_surplus(early_getenv("LD_STATIC_TLS_EXTRA"));
}
/* Data, not the function: libc-tls.c refers to it weakly, and a weak
   call would cost every static program a PLT entry.  */
extern size_t (*const _dl_tls_static_surplus) (void) attribute_hidden;
size_t (*const _dl_tls_static_surplus) (void) = static_tls_surplus;
# endif
#include LDSO_ELFINTERP
#include "../ldso/dl-hash.c"
#define _dl_trace_loaded_objects    0
#include "../ldso/dl-elf.c"
#endif /* SHARED */

#ifdef __SUPPORT_LD_DEBUG__
# define _dl_if_debug_print(fmt, args...) \
	do { \
	if (_dl_debug) \
		dl_nc_dprintf(2, "%s():%d: " fmt, __func__, __LINE__, ## args); \
	} while (0)
#else
# define _dl_if_debug_print(fmt, args...)
#endif

static int do_dlclose(void *, int need_fini);


static const char *const dl_error_names[] = {
	"",
	"File not found",
	"Unable to open /dev/zero",
	"Not an ELF file",
#if defined (__i386__)
	"Not i386 binary",
#elif defined (__sparc__)
	"Not sparc binary",
#elif defined (__mc68000__)
	"Not m68k binary",
#else
	"Unrecognized binary type",
#endif
	"Not an ELF shared library",
	"Unable to mmap file",
	"No dynamic section",
	"Library contains unsupported TLS",
#ifdef ELF_USES_RELOCA
	"Unable to process REL relocs",
#else
	"Unable to process RELA relocs",
#endif
	"Bad handle",
	"Unable to resolve symbol",
	"Cannot allocate memory in static TLS block",
	"Library is being unloaded"
};


#if defined(USE_TLS) && USE_TLS
#ifdef SHARED
/*
 * Systems which do not have tls_index also probably have to define
 * DONT_USE_TLS_INDEX.
 */

# ifndef __TLS_GET_ADDR
#  define __TLS_GET_ADDR __tls_get_addr
# endif

/*
 * Return the symbol address given the map of the module it is in and
 *  the symbol record.  This is used in dl-sym.c.
 */
static void *
internal_function
_dl_tls_symaddr(struct link_map *map, const ElfW(Addr) st_value)
{
# ifndef DONT_USE_TLS_INDEX
	tls_index tmp =
	{
		.ti_module = map->l_tls_modid,
		.ti_offset = st_value
	};

	return __TLS_GET_ADDR (&tmp);
# else
	return __TLS_GET_ADDR (map->l_tls_modid, st_value);
# endif
}
#endif

#if defined(USE_TLS) && USE_TLS
/* Give back the static TLS behind the last block still in use.  Taken
   from the loaded modules rather than from the ones just closed, so that
   it does not matter in which order dlclose removes them.  A hole lower
   down stays unused until everything above it is free.  */
static void
static_tls_shrink(void)
{
	struct elf_resolve *t;
	size_t used = _dl_tls_static_start;

	for (t = _dl_loaded_modules; t; t = t->next) {
		struct link_map *l = (struct link_map *) t;
		size_t end;

		if (l->l_tls_blocksize == 0
		    || l->l_tls_offset == NO_TLS_OFFSET
		    || l->l_tls_offset == FORCED_DYNAMIC_TLS_OFFSET)
			continue;
# if defined(TLS_TCB_AT_TP)
		end = l->l_tls_offset;
# elif defined(TLS_DTV_AT_TP)
		end = l->l_tls_offset + l->l_tls_blocksize;
# else
#  error Either TLS_TCB_AT_TP or TLS_DTV_AT_TP must be defined
# endif
		if (end > used)
			used = end;
	}
	_dl_tls_static_used = used;
}
#endif

/* Returns true when a non-empty entry was found.  */
static bool
remove_slotinfo(size_t idx, struct dtv_slotinfo_list *listp, size_t disp,
	 bool should_be_there)
{
	if (idx - disp >= listp->len) {
		if (listp->next == NULL) {
			/*
			 * The index is not actually valid in the slotinfo list,
			 * because this object was closed before it was fully set
			 * up due to some error.  Search from the end of this
			 * element, not from beyond it.
			 */
			_dl_assert(!should_be_there);
			idx = disp + listp->len;
		} else {
			if (remove_slotinfo(idx, listp->next, disp + listp->len,
					should_be_there))
				return true;

			/*
			 * No non-empty entry. Search from the end of this element's
			 * slotinfo array.
			 */
			idx = disp + listp->len;
		}
	} else {
		struct link_map *old_map = listp->slotinfo[idx - disp].map;

		/*
		 * The entry might still be in its unused state if we are
		 * closing an object that wasn't fully set up.
		 */
		if (__builtin_expect(old_map != NULL, 1)) {
			_dl_assert(old_map->l_tls_modid == idx);

			/* Mark the entry as unused. */
			__atomic_store_n (&listp->slotinfo[idx - disp].gen,
					  _dl_tls_generation + 1, __ATOMIC_RELAXED);
			__atomic_store_n (&listp->slotinfo[idx - disp].map,
					  NULL, __ATOMIC_RELAXED);
		}

		/*
		 * If this is not the last currently used entry no need to
		 * look further; _dl_next_tls_modid can then reuse the ID.
		 */
		if (idx != _dl_tls_max_dtv_idx) {
			_dl_tls_dtv_gaps = true;
			return true;
		}
	}

	while (idx - disp > (disp == 0 ? 1 + _dl_tls_static_nelem : 0)) {
		--idx;

		if (listp->slotinfo[idx - disp].map != NULL) {
			/* Found a new last used index.  */
			__atomic_store_n (&_dl_tls_max_dtv_idx, idx, __ATOMIC_RELAXED);
			return true;
		}
	}

	/* No non-entry in this list element.  */
	return false;
}
#endif

static ptrdiff_t _dl_build_local_scope (struct elf_resolve **list,
	struct elf_resolve *map)
{
	struct elf_resolve **p = list;
	struct init_fini_list *q;

	*p++ = map;
	map->init_flag |= DL_RESERVED;
	if (map->init_fini)
		for (q = map->init_fini; q; q = q->next)
			if (! (q->tpnt->init_flag & DL_RESERVED))
				p += _dl_build_local_scope (p, q->tpnt);
	return p - list;
}

static void *do_dlopen(const char *libname, int flag, ElfW(Addr) from)
{
	struct elf_resolve *tpnt, *tfrom;
	struct dyn_elf *dyn_chain, *rpnt = NULL, *dyn_ptr, *relro_ptr, *handle;
	struct elf_resolve *tpnt1;
	void (*dl_brk) (void);
	int now_flag;
	struct init_fini_list *tmp, *runp, *runp2, *dep_list;
	unsigned int nlist, i;
	struct elf_resolve **init_fini_list;
	static bool _dl_init;
	struct elf_resolve **local_scope;
#if defined(USE_TLS) && USE_TLS
	bool any_tls = false;
#endif

	/* A bit of sanity checking... */
	if (!(flag & (RTLD_LAZY|RTLD_NOW|RTLD_NOLOAD))) {
		_dl_error_number = LD_BAD_HANDLE;
		return NULL;
	}

	if (!_dl_init) {
		_dl_init = true;
		/* Unless set already: ld.so does at the end of its start,
		   and NPTL hands it libc's own malloc.  A dlopen from a
		   preinit function comes before both.  */
		if (_dl_malloc_function == NULL) {
#ifdef SHARED
			_dl_malloc_function = __libc_dl_malloc;
			_dl_free_function = __libc_dl_free;
# if defined(USE_TLS) && USE_TLS
			_dl_realloc_function = __libc_dl_realloc;
			_dl_memalign_function = __libc_dl_memalign;
# endif
#else
			_dl_malloc_function = malloc;
			_dl_free_function = free;
#endif
		}
	}
	/* Cover the trivial case first */
	if (!libname)
		return _dl_symbol_tables;

#ifndef SHARED
# ifdef __SUPPORT_LD_DEBUG__
	_dl_debug = getenv("LD_DEBUG");
	if (_dl_debug) {
		if (strstr(_dl_debug, "all")) {
			_dl_debug_detail = _dl_debug_move = _dl_debug_symbols
				= _dl_debug_reloc = _dl_debug_bindings = _dl_debug_nofixups = (void*)1;
		} else {
			_dl_debug_detail   = strstr(_dl_debug, "detail");
			_dl_debug_move     = strstr(_dl_debug, "move");
			_dl_debug_symbols  = strstr(_dl_debug, "sym");
			_dl_debug_reloc    = strstr(_dl_debug, "reloc");
			_dl_debug_nofixups = strstr(_dl_debug, "nofix");
			_dl_debug_bindings = strstr(_dl_debug, "bind");
		}
	}
# endif
#endif

	dl_map_cache();

	/*
	 * Try and locate the module we were called from - we
	 * need this so that we get the correct RPATH/RUNPATH.  Note that
	 * this is the current behavior under Solaris, but the
	 * ABI+ specifies that we should only use the RPATH from
	 * the application.  Thus this may go away at some time
	 * in the future.
	 */
	{
		struct dyn_elf *dpnt;
		tfrom = NULL;
		for (dpnt = _dl_symbol_tables; dpnt; dpnt = dpnt->next) {
			tpnt = dpnt->dyn;
			if (DL_ADDR_IN_LOADADDR(from, tpnt, tfrom))
				tfrom = tpnt;
		}
	}
	for (rpnt = _dl_symbol_tables; rpnt && rpnt->next; rpnt = rpnt->next)
		continue;

	relro_ptr = rpnt;
	now_flag = (flag & RTLD_NOW) ? RTLD_NOW : 0;
	if (getenv("LD_BIND_NOW"))
		now_flag = RTLD_NOW;

#if !defined SHARED && defined __LDSO_LD_LIBRARY_PATH__
	/* When statically linked, the _dl_library_path is not yet initialized */
	_dl_library_path = getenv("LD_LIBRARY_PATH");
#endif

	/* Try to load the specified library */
	_dl_if_debug_print("Trying to dlopen '%s', RTLD_GLOBAL:%d RTLD_NOW:%d\n",
			(char*)libname, (flag & RTLD_GLOBAL ? 1:0), (now_flag & RTLD_NOW ? 1:0));

	/* From here until the TLS generation is bumped, as loading a module
	   already gives it a TLS module ID.  */
	dl_load_lock();
	tpnt = _dl_load_shared_library(flag & (RTLD_NOLOAD | RTLD_GLOBAL | RTLD_NODELETE),
					&rpnt, tfrom, (char*)libname, 0);
	if (tpnt == NULL) {
		dl_load_unlock();
		dl_unmap_cache();
		return NULL;
	}
#ifdef SHARED
	/* The program itself, found by its path when ld.so was run with it
	   as an argument and mapped it like a library: the global handle,
	   as for a null name.  */
	if (tpnt == _dl_loaded_modules) {
		tpnt->usage_count--;
		dl_load_unlock();
		dl_unmap_cache();
		return _dl_symbol_tables;
	}
#endif
	dyn_chain = (struct dyn_elf *) _dl_malloc(sizeof(struct dyn_elf));
	memset(dyn_chain, 0, sizeof(struct dyn_elf));
	dyn_chain->dyn = tpnt;

	dyn_chain->next_handle = _dl_handles;
	_dl_handles = dyn_ptr = dyn_chain;

	if (tpnt->init_flag & DL_OPENED2) {
		_dl_if_debug_print("Lib: %s already opened\n", libname);
		/* See if there is a handle from an earlier dlopen.  The new
		   handle gets its own copy of its lists and a reference on
		   each module in them, as dlclose drops one from each.  One
		   that was loaded only as a dependency so far has no handle
		   and gets a complete one below.  */
		for (handle = _dl_handles->next_handle; handle; handle = handle->next_handle)
			if (handle->dyn == tpnt)
				break;
		if (handle) {
			nlist = handle->init_fini.nlist;
			init_fini_list = _dl_malloc(nlist * sizeof(struct elf_resolve *));
			for (i = 0; i < nlist; i++) {
				init_fini_list[i] = handle->init_fini.init_fini[i];
				init_fini_list[i]->rtld_flags |= (flag & (RTLD_GLOBAL|RTLD_NODELETE));
				/* The module itself got its reference when
				   it was found.  */
				if (init_fini_list[i] != tpnt)
					init_fini_list[i]->usage_count++;
			}
			dyn_chain->init_fini.init_fini = init_fini_list;
			dyn_chain->init_fini.nlist = nlist;
			for (rpnt = handle->next; rpnt; rpnt = rpnt->next) {
				dyn_ptr->next = _dl_malloc(sizeof(struct dyn_elf));
				memset(dyn_ptr->next, 0, sizeof(struct dyn_elf));
				dyn_ptr->next->prev = dyn_ptr;
				dyn_ptr = dyn_ptr->next;
				dyn_ptr->dyn = rpnt->dyn;
			}
			dl_hold_nodelete(dyn_chain);
			dl_load_unlock();
			dl_unmap_cache();
			return dyn_chain;
		}
	}

	_dl_if_debug_print("Looking for needed libraries\n");
	nlist = 0;
	runp = alloca(sizeof(*runp));
	runp->tpnt = tpnt;
	runp->next = NULL;
	dep_list = runp2 = runp;
	for (; runp; runp = runp->next)	{
		ElfW(Dyn) *dpnt;
		char *lpntstr;

		nlist++;
		runp->tpnt->init_fini = NULL; /* clear any previous dependcies */
		for (dpnt = (ElfW(Dyn) *) runp->tpnt->dynamic_addr; dpnt->d_tag; dpnt++) {
			if (dpnt->d_tag == DT_NEEDED) {
				lpntstr = (char*) (runp->tpnt->dynamic_info[DT_STRTAB] +
						dpnt->d_un.d_val);
				_dl_if_debug_print("Trying to load '%s', needed by '%s'\n",
						lpntstr, runp->tpnt->libname);
				tpnt1 = _dl_load_shared_library(flag & (RTLD_GLOBAL | RTLD_NODELETE),
								&rpnt, runp->tpnt, lpntstr, 0);
				if (!tpnt1)
					goto oops;

				/* This list is for dlsym() and relocation */
				dyn_ptr->next = (struct dyn_elf *) _dl_malloc(sizeof(struct dyn_elf));
				memset (dyn_ptr->next, 0, sizeof (struct dyn_elf));
				dyn_ptr = dyn_ptr->next;
				dyn_ptr->dyn = tpnt1;
				/* Used to record RTLD_LOCAL scope */
				tmp = alloca(sizeof(struct init_fini_list));
				tmp->tpnt = tpnt1;
				tmp->next = runp->tpnt->init_fini;
				runp->tpnt->init_fini = tmp;

				for (tmp=dep_list; tmp; tmp = tmp->next) {
					if (tpnt1 == tmp->tpnt) { /* if match => cirular dependency, drop it */
						_dl_if_debug_print("Circular dependency, skipping '%s',\n",
								   tmp->tpnt->libname);
						tpnt1->usage_count--;
						break;
					}
				}
				if (!tmp) { /* Don't add if circular dependency detected */
					runp2->next = alloca(sizeof(*runp));
					runp2 = runp2->next;
					runp2->tpnt = tpnt1;
					runp2->next = NULL;
				}
			}
		}
	}
	init_fini_list = _dl_malloc(nlist * sizeof(struct elf_resolve *));
	dyn_chain->init_fini.init_fini = init_fini_list;
	dyn_chain->init_fini.nlist = nlist;
	i = 0;
	for (runp2 = dep_list; runp2; runp2 = runp2->next) {
		init_fini_list[i++] = runp2->tpnt;
		/* A module dlopened before has its list already.  */
		if (runp2->tpnt->rtld_local)
			continue;
		for (runp = runp2->tpnt->init_fini; runp; runp = runp->next) {
			if (!(runp->tpnt->rtld_flags & RTLD_GLOBAL)) {
				tmp = _dl_malloc(sizeof(struct init_fini_list));
				tmp->tpnt = runp->tpnt;
				tmp->next = runp2->tpnt->rtld_local;
				runp2->tpnt->rtld_local = tmp;
			}
		}

	}
	/* Build the local scope for the dynamically loaded modules. */
	local_scope = _dl_malloc(nlist * sizeof(struct elf_resolve *)); /* Could it allocated on stack? */
	for (i = 0; i < nlist; i++)
		if (init_fini_list[i]->symbol_scope.r_nlist == 0) {
			int k, cnt;
			cnt = _dl_build_local_scope(local_scope, init_fini_list[i]);
			init_fini_list[i]->symbol_scope.r_list = _dl_malloc(cnt * sizeof(struct elf_resolve *));
			init_fini_list[i]->symbol_scope.r_nlist = cnt;
			_dl_memcpy (init_fini_list[i]->symbol_scope.r_list, local_scope,
					cnt * sizeof (struct elf_resolve *));
			/* Restoring the init_flag.*/
			for (k = 0; k < nlist; k++)
				init_fini_list[k]->init_flag &= ~DL_RESERVED;
		}

	_dl_free(local_scope);

	/* Sort the INIT/FINI list in dependency order. */
	for (runp2 = dep_list; runp2; runp2 = runp2->next) {
		unsigned int j, k;
		for (j = 0; init_fini_list[j] != runp2->tpnt; ++j)
			/* Empty */;
		for (k = j + 1; k < nlist; ++k) {
			struct init_fini_list *ele = init_fini_list[k]->init_fini;

			for (; ele; ele = ele->next) {
				if (ele->tpnt == runp2->tpnt) {
					struct elf_resolve *here = init_fini_list[k];
					_dl_if_debug_print("Move %s from pos %d to %d in INIT/FINI list.\n", here->libname, k, j);
					for (i = (k - j); i; --i)
						init_fini_list[i+j] = init_fini_list[i+j-1];
					init_fini_list[j] = here;
					++j;
					break;
				}
			}
		}
	}
#ifdef __SUPPORT_LD_DEBUG__
	if (_dl_debug) {
		dl_nc_dprintf(2, "\nINIT/FINI order and dependencies:\n");
		for (i = 0; i < nlist; i++) {
			dl_nc_dprintf(2, "lib: %s has deps:\n", init_fini_list[i]->libname);
			runp = init_fini_list[i]->init_fini;
			for (; runp; runp = runp->next)
				dl_nc_dprintf(2, " %s ", runp->tpnt->libname);
			dl_nc_dprintf(2, "\n");
		}
	}
#endif

	_dl_if_debug_print("Beginning dlopen relocation fixups\n");
	/*
	 * OK, now all of the kids are tucked into bed in their proper addresses.
	 * Now we go through and look for REL and RELA records that indicate fixups
	 * to the GOT tables.  We need to do this in reverse order so that COPY
	 * directives work correctly */

#ifdef SHARED
	/*
	 * Get the tail of the list.
	 * In the static case doesn't need to extend the global scope, it is
	 * ready to be used as it is, because _dl_loaded_modules already points
	 * to the dlopened library.
	 */
	/* Extend the global scope by adding the local scope of the dlopened
	   DSO, unless it is in already: a module loaded before as a
	   dependency only, then dlopened.  */
	dl_link_scope(dyn_chain->dyn);
#endif
#ifdef __mips__
	/*
	 * Relocation of the GOT entries for MIPS have to be done
	 * after all the libraries have been loaded.  Only for the ones
	 * this dlopen loaded, at the end of the list: the others are
	 * relocated already.
	 */
	for (tpnt1 = _dl_loaded_modules; tpnt1; tpnt1 = tpnt1->next)
		if (!(tpnt1->init_flag & RELOCS_DONE))
			break;
	if (tpnt1)
		_dl_perform_mips_global_got_relocations(tpnt1, !now_flag);
#endif

	if (_dl_fixup(dyn_chain, &_dl_loaded_modules->symbol_scope, now_flag))
		goto oops;

	if (relro_ptr) {
		for (rpnt = relro_ptr->next; rpnt; rpnt = rpnt->next) {
			if (rpnt->dyn->relro_size)
				_dl_protect_relro(rpnt->dyn);
		}
	}
	/* TODO:  Should we set the protections of all pages back to R/O now ? */


#if defined(USE_TLS) && USE_TLS

	/* As glibc does: all new modules with TLS go into the slotinfo list
	   with the same generation, which is published once, and only then
	   is static TLS set up that relocation had to put off.  A reader of
	   that generation, a TLS descriptor's fast path among them, then
	   finds all of them.  */
	for (i=0; i < nlist; i++) {
		struct elf_resolve *tmp_tpnt = init_fini_list[i];

		/* Only if this object is loaded now and therefore is not yet
		   initialized, and it defines thread local data.  */
		if (!(tmp_tpnt->init_flag & DL_TLS_SLOTINFO)
		    && __builtin_expect (tmp_tpnt->l_tls_blocksize > 0, 0))
			any_tls = true;
	}

	if (any_tls) {
		if (__builtin_expect (_dl_tls_generation + 1 == 0, 0)) {
			_dl_debug_early("TLS generation counter wrapped! Please report this.");
			_dl_exit(30);
		}

		for (i=0; i < nlist; i++) {
			struct elf_resolve *tmp_tpnt = init_fini_list[i];

			/* Not by INIT_FUNCS_CALLED: a dlopen from a
			   constructor finds modules of its caller whose
			   constructors have yet to run.  */
			if (!(tmp_tpnt->init_flag & DL_TLS_SLOTINFO)
			    && tmp_tpnt->l_tls_blocksize > 0) {
				_dl_add_to_slotinfo ((struct link_map*)tmp_tpnt);
				tmp_tpnt->init_flag |= DL_TLS_SLOTINFO;
			}
		}

		/* Publishes the slotinfo entries to __tls_get_addr.  */
		__atomic_store_n (&_dl_tls_generation, _dl_tls_generation + 1,
				  __ATOMIC_RELEASE);

		for (i=0; i < nlist; i++) {
			struct elf_resolve *tmp_tpnt = init_fini_list[i];

			/* Static TLS that could not be initialized at relocation
			   time.  */
			if (tmp_tpnt->l_need_tls_init) {
				tmp_tpnt->l_need_tls_init = 0;
# ifdef SHARED
				_dl_update_slotinfo (tmp_tpnt->l_tls_modid,
						     _dl_tls_generation);
# endif
				_dl_init_static_tls((struct link_map*)tmp_tpnt);
				_dl_assert (tmp_tpnt->l_need_tls_init == 0);
			}
		}
	}

#endif
	/* The loader takes RTLD_GLOBAL and RTLD_NODELETE only for a module
	   it maps; one loaded before, as a dependency, gets them here.  */
	for (i = 0; i < nlist; i++)
		init_fini_list[i]->rtld_flags |= (flag & (RTLD_GLOBAL | RTLD_NODELETE));
	dl_hold_nodelete(dyn_chain);
	dl_load_unlock();

	/* Notify the debugger we have added some objects. */
	if (_dl_debug_addr) {
		dl_brk = (void (*)(void)) _dl_debug_addr->r_brk;
		if (dl_brk != NULL) {
			_dl_debug_addr->r_state = RT_ADD;
			(*dl_brk) ();

			_dl_debug_addr->r_state = RT_CONSISTENT;
			(*dl_brk) ();
		}
	}

	/* Run the ctors and setup the dtors */
	for (i = nlist; i; --i) {
		tpnt = init_fini_list[i-1];
		if (tpnt->init_flag & INIT_FUNCS_CALLED)
			continue;
		tpnt->init_flag |= INIT_FUNCS_CALLED;

#if !defined(__UCLIBC_SKIP_DT_INIT__)
		if (tpnt->dynamic_info[DT_INIT]) {
			void (*dl_elf_func) (void);
			dl_elf_func = (void (*)(void)) DL_RELOC_ADDR(tpnt->loadaddr, tpnt->dynamic_info[DT_INIT]);
			if (dl_elf_func) {
				_dl_if_debug_print("running old-style ctors for library %s at '%p'\n",
						tpnt->libname, dl_elf_func);
				DL_CALL_FUNC_AT_ADDR (dl_elf_func, tpnt->loadaddr, (void(*)(void)));
			}
		}
#endif

		if (tpnt->dynamic_info[DT_INIT_ARRAY]) {
			void (*dl_elf_func) (void);
			dl_elf_func = (void (*)(void)) DL_RELOC_ADDR(tpnt->loadaddr, tpnt->dynamic_info[DT_INIT_ARRAY]);
			if (dl_elf_func) {
				_dl_if_debug_print("running ctors for library %s at '%p'\n",
						tpnt->libname, dl_elf_func);
				_dl_run_init_array(tpnt);
			}
		}
	}

	dl_unmap_cache();
	return (void *) dyn_chain;

oops:
	/* Something went wrong.  Clean up and return NULL.  Still under the
	   TLS lock: a module ID may be taken but not yet in the slotinfo
	   list, and do_dlclose (..., 0) runs no destructors.  */
	dl_unmap_cache();
	if (dyn_chain->init_fini.nlist == 0) {
		/* A dependency was missing: unload what was loaded so far,
		   each module once, as dep_list holds it.  */
		nlist = 0;
		for (runp = dep_list; runp; runp = runp->next)
			nlist++;
		init_fini_list = _dl_malloc(nlist * sizeof(struct elf_resolve *));
		if (init_fini_list) {
			i = 0;
			for (runp = dep_list; runp; runp = runp->next)
				init_fini_list[i++] = runp->tpnt;
			dyn_chain->init_fini.init_fini = init_fini_list;
			dyn_chain->init_fini.nlist = nlist;
		}
	}
	do_dlclose(dyn_chain, 0);
	dl_load_unlock();
	return NULL;
}

void *dlopen(const char *libname, int flag)
{
	void *ret;

	__UCLIBC_MUTEX_CONDITIONAL_LOCK(_dl_mutex, 1);
	ret = do_dlopen(libname, flag,
			(ElfW(Addr)) __builtin_return_address(0));
	__UCLIBC_MUTEX_CONDITIONAL_UNLOCK(_dl_mutex, 1);

	return ret;
}

static void *do_dlsym(void *vhandle, const char *name, void *caller_address)
{
	struct elf_resolve *tpnt, *tfrom;
	struct dyn_elf *handle;
	ElfW(Addr) from = 0;
	struct dyn_elf *rpnt;
	void *ret;
	struct symbol_ref sym_ref = { NULL, NULL };
	/* Nastiness to support underscore prefixes.  */
#ifdef __UCLIBC_UNDERSCORES__
	char tmp_buf[80];
	char *name2 = tmp_buf;
	size_t nlen = strlen (name) + 1;
	if (nlen + 1 > sizeof (tmp_buf))
		name2 = malloc (nlen + 1);
	if (name2 == 0) {
		_dl_error_number = LD_ERROR_MMAP_FAILED;
		return 0;
	}
	name2[0] = '_';
	memcpy (name2 + 1, name, nlen);
#else
	const char *name2 = name;
#endif
	handle = (struct dyn_elf *) vhandle;

	/* First of all verify that we have a real handle
	   of some kind.  Return NULL if not a valid handle. */

	if (handle == NULL)
		handle = _dl_symbol_tables;
	else if (handle != RTLD_NEXT && handle != _dl_symbol_tables) {
		for (rpnt = _dl_handles; rpnt; rpnt = rpnt->next_handle)
			if (rpnt == handle)
				break;
		if (!rpnt) {
			_dl_error_number = LD_BAD_HANDLE;
			ret = NULL;
			goto out;
		}
	} else if (handle == RTLD_NEXT) {
		/*
		 * Try and locate the module we were called from - we
		 * need this so that we know where to start searching
		 * from.  We never pass RTLD_NEXT down into the actual
		 * dynamic loader itself, as it doesn't know
		 * how to properly treat it.
		 */
		from = (ElfW(Addr)) caller_address;

		tfrom = NULL;
		for (rpnt = _dl_symbol_tables; rpnt; rpnt = rpnt->next) {
			tpnt = rpnt->dyn;
			if (DL_ADDR_IN_LOADADDR(from, tpnt, tfrom)) {
				tfrom = tpnt;
				handle = rpnt->next;
			}
		}
	}
	tpnt = NULL;
	if (handle == _dl_symbol_tables)
		tpnt = handle->dyn; /* Only search RTLD_GLOBAL objs if global object */

	do {
		ret = _dl_find_hash(name2, &handle->dyn->symbol_scope, tpnt, ELF_RTYPE_CLASS_DLSYM, &sym_ref);
		if (ret != NULL)
			break;
		handle = handle->next;
	} while (from && handle);

#if defined(USE_TLS) && USE_TLS && defined SHARED
	if (sym_ref.sym && (ELF_ST_TYPE(sym_ref.sym->st_info) == STT_TLS) && (sym_ref.tpnt)) {
		/* The found symbol is a thread-local storage variable.
		Return its address for the current thread.  */
		ret = _dl_tls_symaddr ((struct link_map *)sym_ref.tpnt, (ElfW(Addr))ret);
	}
#endif

	/*
	 * Nothing found.
	 */
	if (!ret)
		_dl_error_number = LD_NO_SYMBOL;
out:
#ifdef __UCLIBC_UNDERSCORES__
	if (name2 != tmp_buf)
		free (name2);
#endif
	return ret;
}

void *dlsym(void *vhandle, const char *name)
{
	void *ret;

	__UCLIBC_MUTEX_CONDITIONAL_LOCK(_dl_mutex, 1);
	ret = do_dlsym(vhandle, name, __builtin_return_address(0));
	__UCLIBC_MUTEX_CONDITIONAL_UNLOCK(_dl_mutex, 1);

	return ret;
}

static int do_dlclose(void *vhandle, int need_fini)
{
	struct dyn_elf *rpnt, *rpnt1, *rpnt1_tmp;
	struct init_fini_list *runp, *tmp;
	ElfW(Phdr) *ppnt;
	struct elf_resolve *tpnt, *run_tpnt;
	int (*dl_elf_fini) (void);
	void (*dl_brk) (void);
	struct dyn_elf *handle;
	ElfW(Addr) end = 0, start = (ElfW(Addr))(~0ULL);
	unsigned int i, j;
	struct r_scope_elem *ls;
	bool *gone, any_gone = false;

#if defined(USE_TLS) && USE_TLS
	bool any_tls = false;
	struct link_map *tls_lmap;
#endif

	handle = (struct dyn_elf *) vhandle;
	if (handle == _dl_symbol_tables)
		return 0;
	/* The lists and use counts change under the TLS lock, which fork
	   takes; the destructors run outside it.  */
	dl_tls_lock();
	rpnt1 = NULL;
	for (rpnt = _dl_handles; rpnt; rpnt = rpnt->next_handle) {
		if (rpnt == handle)
			break;
		rpnt1 = rpnt;
	}

	if (!rpnt) {
		dl_tls_unlock();
		_dl_error_number = LD_BAD_HANDLE;
		return 1;
	}
	if (rpnt1)
		rpnt1->next_handle = rpnt->next_handle;
	else
		_dl_handles = rpnt->next_handle;
	_dl_if_debug_print("%s: usage count: %d\n",
			handle->dyn->libname, handle->dyn->usage_count);
	dl_tls_unlock();

	/* OK, this is a valid handle - now close out the file.  A destructor
	   may dlclose another handle, which can unload modules of this list
	   that this call leaves loaded: count each module down just before
	   its destructors, and later touch only the modules this call took
	   to zero.  */
	gone = alloca(handle->init_fini.nlist * sizeof(*gone));
	for (j = 0; j < handle->init_fini.nlist; ++j) {
		tpnt = handle->init_fini.init_fini[j];
		dl_tls_lock();
		gone[j] = --tpnt->usage_count == 0;
		dl_tls_unlock();
		if (gone[j]) {
			any_gone = true;
			bool fini = (tpnt->dynamic_info[DT_FINI]
				     || tpnt->dynamic_info[DT_FINI_ARRAY])
				    && need_fini
				    && !(tpnt->init_flag & FINI_FUNCS_CALLED);

			/* From here dlopen refuses it, also when it has no
			   destructors to run.  */
			tpnt->init_flag |= FINI_FUNCS_CALLED;
			if (fini) {

				if (tpnt->dynamic_info[DT_FINI_ARRAY]) {
					dl_elf_fini = (int (*)(void)) DL_RELOC_ADDR(tpnt->loadaddr, tpnt->dynamic_info[DT_FINI_ARRAY]);
					_dl_if_debug_print("running dtors for library %s at '%p'\n",
							tpnt->libname, dl_elf_fini);
					_dl_run_fini_array(tpnt);
				}

#if !defined(__UCLIBC_SKIP_DT_FINI__)
				if (tpnt->dynamic_info[DT_FINI]) {
					dl_elf_fini = (int (*)(void)) DL_RELOC_ADDR(tpnt->loadaddr, tpnt->dynamic_info[DT_FINI]);
					_dl_if_debug_print("running old-style dtors for library %s at '%p'\n",
							tpnt->libname, dl_elf_fini);
					DL_CALL_FUNC_AT_ADDR (dl_elf_fini, tpnt->loadaddr, (int (*)(void)));
				}
#endif
			}
		}
	}

	/* The destructors have run; the modules leave the lists and the
	   TLS bookkeeping.  dl_iterate_phdr reads the list and the modules
	   without the TLS lock, under its own: taken first, as a callback
	   may need the TLS lock for a variable of its own, and only if
	   there is something to take out, as a callback may call into
	   libdl.  */
	if (any_gone)
		_dl_iterate_phdr_lock_hook(1);
	dl_tls_lock();
	for (j = 0; j < handle->init_fini.nlist; ++j) {
		tpnt = handle->init_fini.init_fini[j];
		if (gone[j]) {
			/* Out of the global scope if dlopen linked it in.  */
			for (ls = &_dl_loaded_modules->symbol_scope; ls->next; ls = ls->next)
				if (ls->next == &tpnt->symbol_scope) {
					ls->next = ls->next->next;
					break;
				}

#ifdef __DSBT__
			/* Give its slot of the DSBT back, in the table of ld.so
			   and in those of the modules that stay: a module loaded
			   later gets the slot, and none of them keeps a pointer
			   into this one.  */
			if (tpnt->dsbt_index != 0
			    && _dl_ldso_dsbt[tpnt->dsbt_index] == tpnt->dsbt_table) {
				struct elf_resolve *t;

				_dl_ldso_dsbt[tpnt->dsbt_index] = NULL;
				for (t = _dl_loaded_modules; t; t = t->next)
					if (t != tpnt
					    && tpnt->dsbt_index < t->dsbt_size)
						t->dsbt_table[tpnt->dsbt_index] = NULL;
			}
#endif

			_dl_if_debug_print("unmapping: %s\n", tpnt->libname);
			end = 0;
			start = (ElfW(Addr))(~0ULL);
			for (i = 0, ppnt = tpnt->ppnt;
					i < tpnt->n_phent; ppnt++, i++) {
				if (ppnt->p_type != PT_LOAD)
					continue;
				if (ppnt->p_vaddr < start)
					start = ppnt->p_vaddr;
				if (end < ppnt->p_vaddr + ppnt->p_memsz)
					end = ppnt->p_vaddr + ppnt->p_memsz;
			}

#if defined(USE_TLS) && USE_TLS
			/* Do the cast to make things easy. */
			tls_lmap = (struct link_map *) tpnt;

			/* Remove the object from the dtv slotinfo array if it uses TLS. */
			if (__builtin_expect (tls_lmap->l_tls_blocksize > 0, 0)) {
				any_tls = true;

				if (_dl_tls_dtv_slotinfo_list != NULL
						&& ! remove_slotinfo (tls_lmap->l_tls_modid,
						_dl_tls_dtv_slotinfo_list, 0,
						(tpnt->init_flag & DL_TLS_SLOTINFO)))
					/* All dynamically loaded modules with TLS are unloaded. */
					__atomic_store_n (&_dl_tls_max_dtv_idx,
							  _dl_tls_static_nelem,
							  __ATOMIC_RELAXED);

				/* Static TLS is given back below, once all of the
				   modules are gone.  */
				if (tls_lmap->l_tls_offset == NO_TLS_OFFSET
				    || tls_lmap->l_tls_offset == FORCED_DYNAMIC_TLS_OFFSET) {

#define TLS_DTV_UNALLOCATED	((void *) -1l)

					dtv_t *dtv = THREAD_DTV ();

					/* This thread's DTV may not reach the module, as
					   when dlopen failed before it was ever used.  */
					if (tls_lmap->l_tls_modid <= dtv[-1].counter &&
					    !(dtv[tls_lmap->l_tls_modid].pointer.is_static) &&
					    dtv[tls_lmap->l_tls_modid].pointer.val != TLS_DTV_UNALLOCATED) {
						/* Note that free is called for NULL is well.  We
						deallocate even if it is this dtv entry we are
						supposed to load.  The reason is that we call
						memalign and not malloc.  */
						_dl_free (dtv[tls_lmap->l_tls_modid].pointer.val);
						dtv[tls_lmap->l_tls_modid].pointer.val = TLS_DTV_UNALLOCATED;
					}
				}
			}
#endif

			end = (end + ADDR_ALIGN) & PAGE_ALIGN;
			start = start & ~ADDR_ALIGN;
			if (end > start) {
				_dl_if_debug_print("unmapping: %s at %p with length: '%p' until %p\n", tpnt->libname, (void *)tpnt->mapaddr, (void *)(end - start), (void *)(tpnt->mapaddr + (end - start)));
				DL_LIB_UNMAP (tpnt, end - start);
			}
			else {
				_dl_if_debug_print("NOT unmapping: %s at %p. start<end ('%p'<'%p')", tpnt->libname, (void *)tpnt->mapaddr, (void *)start, (void *)end);
			}
			/* Free elements in RTLD_LOCAL scope list */
			for (runp = tpnt->rtld_local; runp; runp = tmp) {
				tmp = runp->next;
				_dl_free(runp);
			}

			/* Next, remove tpnt from the loaded_module list */
			if (_dl_loaded_modules == tpnt) {
				_dl_loaded_modules = tpnt->next;
				if (_dl_loaded_modules)
					_dl_loaded_modules->prev = 0;
			} else {
				for (run_tpnt = _dl_loaded_modules; run_tpnt; run_tpnt = run_tpnt->next) {
					if (run_tpnt->next == tpnt) {
						_dl_if_debug_print("removing loaded_modules: %s\n", tpnt->libname);
						run_tpnt->next = run_tpnt->next->next;
						if (run_tpnt->next)
							run_tpnt->next->prev = run_tpnt;
						break;
					}
				}
			}
			++_dl_load_subs;

			/* Next, remove tpnt from the global symbol table list */
			if (_dl_symbol_tables) {
				if (_dl_symbol_tables->dyn == tpnt) {
					_dl_symbol_tables = _dl_symbol_tables->next;
					if (_dl_symbol_tables)
						_dl_symbol_tables->prev = 0;
				} else {
					for (rpnt1 = _dl_symbol_tables; rpnt1->next; rpnt1 = rpnt1->next) {
						if (rpnt1->next->dyn == tpnt) {
							_dl_if_debug_print("removing symbol_tables: %s\n", tpnt->libname);
							rpnt1_tmp = rpnt1->next->next;
							_dl_free(rpnt1->next);
							rpnt1->next = rpnt1_tmp;
							if (rpnt1->next)
								rpnt1->next->prev = rpnt1;
							break;
						}
					}
				}
			}
			_dl_free(tpnt->libname);
			_dl_free(tpnt->symbol_scope.r_list);
			_dl_free(tpnt);
		}
	}
	if (any_gone)
		_dl_iterate_phdr_lock_hook(0);

	for (rpnt1 = handle->next; rpnt1; rpnt1 = rpnt1_tmp) {
		rpnt1_tmp = rpnt1->next;
		_dl_free(rpnt1);
	}
	_dl_free(handle->init_fini.init_fini);
	_dl_free(handle);

#if defined(USE_TLS) && USE_TLS
	/* If we removed any object which uses TLS bump the generation counter.  */
	if (any_tls) {
		if (__builtin_expect(_dl_tls_generation + 1 == 0, 0)) {
			_dl_debug_early("TLS generation counter wrapped!  Please report to the uClibc mailing list.\n");
			_dl_exit(30);
		}
		__atomic_store_n (&_dl_tls_generation, _dl_tls_generation + 1,
				  __ATOMIC_RELEASE);

		static_tls_shrink();
	}
#endif
	dl_tls_unlock();

	if (_dl_debug_addr) {
		dl_brk = (void (*)(void)) _dl_debug_addr->r_brk;
		if (dl_brk != NULL) {
			_dl_debug_addr->r_state = RT_DELETE;
			(*dl_brk) ();

			_dl_debug_addr->r_state = RT_CONSISTENT;
			(*dl_brk) ();
		}
	}

	return 0;
}

int dlclose(void *vhandle)
{
	int ret;

	__UCLIBC_MUTEX_CONDITIONAL_LOCK(_dl_mutex, 1);
	ret = do_dlclose(vhandle, 1);
	__UCLIBC_MUTEX_CONDITIONAL_UNLOCK(_dl_mutex, 1);

	return ret;
}

char *dlerror(void)
{
	const char *retval;

	if (!_dl_error_number)
		return NULL;
	retval = dl_error_names[_dl_error_number];
	_dl_error_number = 0;
	return (char *)retval;
}

#ifdef __USE_GNU
static int do_dladdr(const void *__address, Dl_info * __info)
{
	struct elf_resolve *pelf;
	struct elf_resolve *rpnt;

	dl_map_cache();

	/*
	 * Try and locate the module address is in
	 */
	pelf = NULL;

	_dl_if_debug_print("__address: %p  __info: %p\n", __address, __info);

	__address = DL_LOOKUP_ADDRESS (__address);

	for (rpnt = _dl_loaded_modules; rpnt; rpnt = rpnt->next) {
		struct elf_resolve *tpnt;

		tpnt = rpnt;

		_dl_if_debug_print("Module \"%s\" at %p\n",
		                   tpnt->libname, DL_LOADADDR_BASE(tpnt->loadaddr));

		if (DL_ADDR_IN_LOADADDR((ElfW(Addr)) __address, tpnt, pelf))
			pelf = tpnt;
	}

	if (!pelf) {
		return 0;
	}

	/*
	 * Try and locate the symbol of address
	 */

	{
		char *strtab;
		ElfW(Sym) *symtab;
		unsigned int hn, si, sn, sf;
		ElfW(Addr) sa = 0;

		/* Set the info for the object the address lies in */
		__info->dli_fname = pelf->libname;
		__info->dli_fbase = (void *)pelf->mapaddr;

		symtab = (ElfW(Sym) *) (pelf->dynamic_info[DT_SYMTAB]);
		strtab = (char *) (pelf->dynamic_info[DT_STRTAB]);

		sf = sn = 0;

#ifdef __LDSO_GNU_HASH_SUPPORT__
		if (pelf->l_gnu_bitmask) {
			for (hn = 0; hn < pelf->nbucket; hn++) {
				unsigned int ci = pelf->l_gnu_buckets[hn];
				if (!ci)
					continue;

				const Elf32_Word *hasharr = &pelf->l_gnu_chain_zero[ci];
				do {
					ElfW(Addr) symbol_addr;

					si = ELF_MACHINE_HASH_SYMIDX(pelf, hasharr);

					symbol_addr = (ElfW(Addr)) DL_RELOC_ADDR(pelf->loadaddr, symtab[si].st_value);
					if ((symtab[si].st_shndx != SHN_UNDEF
						 || symtab[si].st_value != 0)
						&& ELF_ST_TYPE(symtab[si].st_info) != STT_TLS
						&& DL_ADDR_SYM_MATCH(symbol_addr, &symtab[si], sa,
											 (ElfW(Addr)) __address)) {
						sa = symbol_addr;
						sn = si;
						sf = 1;
					}
					_dl_if_debug_print("Symbol \"%s\" at %p\n", strtab + symtab[si].st_name, symbol_addr);
				} while ((*hasharr++ & 1u) == 0);
			}
		} else
#endif
		for (hn = 0; hn < pelf->nbucket; hn++) {
			for (si = pelf->elf_buckets[hn]; si; si = pelf->chains[si]) {
				ElfW(Addr) symbol_addr;

				symbol_addr = (ElfW(Addr)) DL_RELOC_ADDR(pelf->loadaddr, symtab[si].st_value);
				if ((symtab[si].st_shndx != SHN_UNDEF
					 || symtab[si].st_value != 0)
					&& ELF_ST_TYPE(symtab[si].st_info) != STT_TLS
					&& DL_ADDR_SYM_MATCH(symbol_addr, &symtab[si], sa,
										 (ElfW(Addr)) __address)) {
					sa = symbol_addr;
					sn = si;
					sf = 1;
				}

				_dl_if_debug_print("Symbol \"%s\" at %p\n",
				                   strtab + symtab[si].st_name, symbol_addr);
			}
		}

		if (sf) {
			/* A nearest symbol has been found; fill the entries */
			__info->dli_sname = strtab + symtab[sn].st_name;
			__info->dli_saddr = (void *)sa;
		} else {
			/* No symbol found, fill entries with NULL value,
			only the containing object will be returned. */
			__info->dli_sname = NULL;
			__info->dli_saddr = NULL;
		}
		return 1;
	}
}
#endif

int dladdr(const void *__address, Dl_info * __info)
{
	int ret;

	__UCLIBC_MUTEX_CONDITIONAL_LOCK(_dl_mutex, 1);
	ret = do_dladdr(__address, __info);
	__UCLIBC_MUTEX_CONDITIONAL_UNLOCK(_dl_mutex, 1);

	return ret;
}
