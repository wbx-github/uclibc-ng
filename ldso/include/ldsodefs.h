#ifndef _LDSODEFS_H
#define _LDSODEFS_H     1

#include <bits/kernel-features.h>

#include <features.h>
#include <tls.h>

/* gcc before 4.7 has no __atomic builtins; the loader and NPTL use them
   for loads and stores only.  There a volatile access stands in, and
   acquire and release add a compiler barrier: enough on one CPU, not
   on SMP hardware that reorders memory accesses.  */
#ifndef __ATOMIC_RELAXED
# define __ATOMIC_RELAXED	0
# define __ATOMIC_ACQUIRE	2
# define __ATOMIC_RELEASE	3
# define __atomic_load_n(p, mo)						\
  ({ __typeof__ (*(p)) __al_v = *(volatile __typeof__ (*(p)) *) (p);	\
     if ((mo) != __ATOMIC_RELAXED)					\
       __asm__ __volatile__ ("" ::: "memory");				\
     __al_v; })
# define __atomic_store_n(p, v, mo)					\
  do {									\
    if ((mo) != __ATOMIC_RELAXED)					\
      __asm__ __volatile__ ("" ::: "memory");				\
    *(volatile __typeof__ (*(p)) *) (p) = (v);				\
  } while (0)
#endif

#ifdef __mips__
/* The MIPS ABI specifies that the dynamic section has to be read-only.  */

#define DL_RO_DYN_SECTION 1

/* TODO: Import in 64-bit relocations from glibc. */
#endif

#ifndef SHARED
# define EXTERN extern
#else
# ifdef IS_IN_rtld
#  define EXTERN
# else
#  define EXTERN extern
# endif
#endif

/* Non-shared code has no support for multiple namespaces.  */
#ifdef SHARED
# define DL_NNS 16
#else
# define DL_NNS 1
#endif

#define GL(x) _##x
#define GLRO(x) _##x

#ifndef NO_TLS_OFFSET
# define NO_TLS_OFFSET	0
#endif
/* l_tls_offset of a dlopened module that a thread already reached
   through __tls_get_addr: it stays out of the static TLS block.  */
#if NO_TLS_OFFSET == 0
# define FORCED_DYNAMIC_TLS_OFFSET	-1
#elif NO_TLS_OFFSET == -1
# define FORCED_DYNAMIC_TLS_OFFSET	-2
#else
# error "FORCED_DYNAMIC_TLS_OFFSET is not defined"
#endif

/* Variable pointing to the end of the stack (or close to it).  This value
   must be constant over the runtime of the application.  Some programs
   might use the variable which results in copy relocations on some
   platforms.  But this does not matter, ld.so can always use the local
   copy.  */
extern void *__libc_stack_end;

/* Determine next available module ID.  */
extern size_t _dl_next_tls_modid (struct link_map *map) internal_function attribute_hidden;

/* Calculate offset of the TLS blocks in the static TLS block.  */
extern void _dl_determine_tlsoffset (void) internal_function attribute_hidden;


/* Allocate memory for static TLS block (unless MEM is nonzero) and dtv.  */
extern void *_dl_allocate_tls (void *mem) internal_function;

/* Get size and alignment requirements of the static TLS block.  */
extern void _dl_get_tls_static_info (size_t *sizep, size_t *alignp)
     internal_function;

extern int _dl_try_allocate_static_tls (struct link_map* map)
     internal_function attribute_hidden;

#ifdef __UCLIBC_DLOPEN_STATIC_TLS__
/* The room in the static TLS block for libraries dlopen loads later:
   the configured size, or LD_STATIC_TLS_EXTRA, ENV here, if that is a
   larger number of bytes.  A value beyond a quarter of the address
   space is ignored, so that adding it to the block's size cannot wrap
   around.  */
static __inline__ size_t
_dl_static_tls_surplus (const char *env)
{
	size_t size = __UCLIBC_DLOPEN_STATIC_TLS__, val = 0;

	if (env == NULL || *env == '\0')
		return size;
	for (; *env >= '0' && *env <= '9'; env++) {
		if (val > ((size_t) -1 / 4 - (*env - '0')) / 10)
			return size;
		val = val * 10 + (*env - '0');
	}
	return *env == '\0' && val > size ? val : size;
}
#endif

extern unsigned long _dl_error_number;

/* For a relocation that needs the module's TLS in the static block.  When
   there is no room, the relocation fails: dlopen returns NULL and dlerror
   says why, and a program that needs the module from the start does not
   start.  Only for use in a relocation function, where 1 means failure.  */
#define CHECK_STATIC_TLS(sym_map)											\
	do {																	\
		if (__builtin_expect ((sym_map)->l_tls_offset == NO_TLS_OFFSET		\
		     || (sym_map)->l_tls_offset == FORCED_DYNAMIC_TLS_OFFSET, 0)	\
		    && _dl_try_allocate_static_tls (sym_map)) {						\
			_dl_error_number = LD_ERROR_STATIC_TLS;						\
			return 1;													\
		}																	\
	} while (0)
#define TRY_STATIC_TLS(sym_map)												\
	(__builtin_expect ((sym_map)->l_tls_offset != FORCED_DYNAMIC_TLS_OFFSET, 1)	\
	 && (__builtin_expect ((sym_map)->l_tls_offset != NO_TLS_OFFSET, 1)		\
		 || _dl_try_allocate_static_tls (sym_map) == 0))

/* These are internal entry points to the two halves of _dl_allocate_tls,
   only used within rtld.c itself at startup time.  */
extern void *_dl_allocate_tls_storage (void)
     internal_function attribute_hidden;
extern void *_dl_allocate_tls_init (void *) internal_function;

/* Deallocate memory allocated with _dl_allocate_tls.  */
extern void _dl_deallocate_tls (void *tcb, bool dealloc_tcb) internal_function;

extern void _dl_nothread_init_static_tls (struct link_map *) attribute_hidden;

/* Highest dtv index currently needed.  */
EXTERN size_t _dl_tls_max_dtv_idx;
/* Flag signalling whether there are gaps in the module ID allocation.  */
EXTERN bool _dl_tls_dtv_gaps;
/* Information about the dtv slots.  */
EXTERN struct dtv_slotinfo_list
{
  size_t len;
  struct dtv_slotinfo_list *next;
  struct dtv_slotinfo
  {
    size_t gen;
    bool is_static;
    struct link_map *map;
  } slotinfo[];
} *_dl_tls_dtv_slotinfo_list;
/* Number of modules in the static TLS block.  */
EXTERN size_t _dl_tls_static_nelem;
/* Size of the static TLS block.  */
EXTERN size_t _dl_tls_static_size;
/* Size actually allocated in the static TLS block.  */
EXTERN size_t _dl_tls_static_used;
/* _dl_tls_static_used for the modules there from the start, below which
   dlclose never gives anything back.  */
EXTERN size_t _dl_tls_static_start;
/* Alignment requirement of the static TLS block.  */
EXTERN size_t _dl_tls_static_align;
/* Function pointer for catching TLS errors.  */
#if 1 /* def _LIBC_REENTRANT */
EXTERN void **(*_dl_error_catch_tsd) (void) __attribute__ ((const));
#endif

/* Number of additional entries in the slotinfo array of each slotinfo
   list element.  A large number makes it almost certain take we never
   have to iterate beyond the first element in the slotinfo list.  */
# define TLS_SLOTINFO_SURPLUS (62)

/* Number of additional slots in the dtv allocated.  */
# define DTV_SURPLUS	(14)

/* Initial dtv of the main thread, not allocated with normal malloc.  */
EXTERN void *_dl_initial_dtv;
/* Generation counter for the dtv.  */
EXTERN size_t _dl_tls_generation;

EXTERN void (*_dl_init_static_tls) (struct link_map *);

/* Lock (1) or unlock (0) the TLS bookkeeping: module IDs, the slotinfo
   list and the static TLS block.  Recursive.  It lives in libc;
   ld.so reaches it through _dl_tls_lock_fn, which stays NULL until libc
   is initialized, while there is only one thread.  */
extern void _dl_tls_lock_hook (int lock) attribute_hidden;
#ifdef SHARED
EXTERN void (*_dl_tls_lock_fn) (int);
#endif
#if defined SHARED && defined IS_IN_rtld
# define _dl_tls_lock_get()	(_dl_tls_lock_fn)
#else
# define _dl_tls_lock_get()	(&_dl_tls_lock_hook)
#endif

/* We have the auxiliary vector.  */
#define HAVE_AUX_VECTOR

/* We can assume that the kernel always provides the AT_UID, AT_EUID,
   AT_GID, and AT_EGID values in the auxiliary vector from 2.4.0 or so on.  */
#if __ASSUME_AT_XID
# define HAVE_AUX_XID
#endif

/* We can assume that the kernel always provides the AT_SECURE value
   in the auxiliary vector from 2.5.74 or so on.  */
#if __ASSUME_AT_SECURE
# define HAVE_AUX_SECURE
#endif

/* Starting with one of the 2.4.0 pre-releases the Linux kernel passes
   up the page size information.  */
#if __ASSUME_AT_PAGESIZE
# define HAVE_AUX_PAGESIZE
#endif

#endif
