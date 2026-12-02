/* Get loaded objects program headers.

  Based on GNU C library (file: libc/elf/dl-iteratephdr.c)

  Copyright (C) 2001,2002,2003,2004,2006,2007 Free Software Foundation, Inc.
  Contributed by Jakub Jelinek <jakub@redhat.com>, 2001.

  Copyright (C) 2008 STMicroelectronics Ltd.
  Author: Carmelo Amoroso <carmelo.amoroso@st.com>

  Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/


#include <link.h>
#include <ldso.h>
#include <bits/uClibc_mutex.h>
#include "internal/fork_hooks.h"

/* we want this in libc but nowhere else */
#ifdef __USE_GNU

/* Serialize the callback invocations.  glibc holds the loader's
   dl_load_write_lock across dl_iterate_phdr; some callers (notably the
   libgcc unwinder's _Unwind_IteratePhdrCallback) rely on that and mutate
   shared state from the callback without locking themselves.  Without
   serialization, concurrent unwinds (e.g. many threads cancelling at once)
   corrupt that state and spin.  */
__UCLIBC_MUTEX_STATIC(_dl_iterate_phdr_lock,
		      PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP);

/* For the child of fork; data for the weak reference there.  */
static void iterate_phdr_reset (void)
{
	__UCLIBC_MUTEX_INIT_VAR(_dl_iterate_phdr_lock);
}
void (*const _dl_iterate_phdr_reset) (void) attribute_hidden
	= iterate_phdr_reset;

/* For dlclose, which takes the modules it unloads off the list and frees
   them under this lock, so that no callback is shown one meanwhile.  */
void attribute_hidden
_dl_iterate_phdr_lock_hook (int lock)
{
	if (lock)
		__UCLIBC_MUTEX_LOCK_CANCEL_UNSAFE(_dl_iterate_phdr_lock);
	else
		__UCLIBC_MUTEX_UNLOCK_CANCEL_UNSAFE(_dl_iterate_phdr_lock);
}

/* The kernel's vDSO is not a loaded module, so the list above does not
   cover it -- but the signal trampoline the kernel returns through lives
   there, and only the vDSO's own program headers describe its unwind
   tables.  Report it like glibc does, so that unwinding out of a signal
   handler works.  */
static int
iterate_vdso (int (*callback) (struct dl_phdr_info *info, size_t size, void *data),
	      void *data, unsigned long long adds, unsigned long long subs)
{
/* Not on FDPIC and DSBT, where dlpi_addr is a load map rather than an
   address (see include/link.h): the vDSO would need a map of its own, and
   those targets never get one -- the load map exists because there is no
   MMU, and the kernel provides a vDSO only when there is.  */
#if !defined(__FRV_FDPIC__) && !defined(__BFIN_FDPIC__) && !defined(__FDPIC__) \
    && !defined(__DSBT__)
	ElfW(Ehdr) *ehdr = (ElfW(Ehdr) *) _dl_auxvt[AT_SYSINFO_EHDR].a_un.a_val;
	ElfW(Phdr) *phdr;
	struct dl_phdr_info info;
	size_t i;

	if (_dl_auxvt[AT_SYSINFO_EHDR].a_type != AT_SYSINFO_EHDR || ehdr == NULL)
		return 0;

	phdr = (ElfW(Phdr) *) ((char *) ehdr + ehdr->e_phoff);
	info.dlpi_addr = (ElfW(Addr)) ehdr;
	for (i = 0; i < ehdr->e_phnum; i++)
		if (phdr[i].p_type == PT_LOAD) {
			/* The load bias, as for any other ET_DYN object.  */
			info.dlpi_addr = (ElfW(Addr)) ehdr - phdr[i].p_vaddr;
			break;
		}
	info.dlpi_name = "linux-vdso.so.1";
	info.dlpi_phdr = phdr;
	info.dlpi_phnum = ehdr->e_phnum;
	info.dlpi_adds = adds;
	info.dlpi_subs = subs;
	info.dlpi_tls_modid = 0;
	info.dlpi_tls_data = NULL;

	return callback (&info, sizeof (struct dl_phdr_info), data);
#else
	return 0;
#endif
}

static int
__dl_iterate_phdr (int (*callback) (struct dl_phdr_info *info, size_t size, void *data), void *data)
{
	int ret = 0;
#ifndef __ARCH_HAS_NO_SHARED__
	struct elf_resolve *l;
	struct dl_phdr_info info;

	__UCLIBC_MUTEX_CONDITIONAL_LOCK(_dl_iterate_phdr_lock, 1);
	for (l = _dl_loaded_modules; l != NULL; l = l->next) {
#if defined(__FRV_FDPIC__) || defined(__BFIN_FDPIC__) || defined(__SH_FDPIC__)
		info.dlpi_addr = (struct elf32_fdpic_loadaddr) {0, 0};
#else
		info.dlpi_addr = l->loadaddr;
#endif
		info.dlpi_name = l->libname;
		info.dlpi_phdr = l->ppnt;
		info.dlpi_phnum = l->n_phent;
		info.dlpi_adds = _dl_load_adds;
		info.dlpi_subs = _dl_load_subs;
#if defined(USE_TLS) && USE_TLS
		info.dlpi_tls_modid = l->l_tls_modid;
# ifdef SHARED
		/* Resolves into ld.so at runtime; static libc has no DTV.  */
		info.dlpi_tls_data = _dl_tls_get_addr_soft((struct link_map *) l);
# else
		info.dlpi_tls_data = NULL;
# endif
#else
		info.dlpi_tls_modid = 0;
		info.dlpi_tls_data = NULL;
#endif
		ret = callback (&info, sizeof (struct dl_phdr_info), data);
		if (ret)
			break;
	}
	if (ret == 0)
		ret = iterate_vdso (callback, data, _dl_load_adds, _dl_load_subs);
	__UCLIBC_MUTEX_CONDITIONAL_UNLOCK(_dl_iterate_phdr_lock, 1);
#else
	ret = iterate_vdso (callback, data, 0, 0);
#endif
	return ret;
}

# ifdef SHARED

weak_alias(__dl_iterate_phdr, dl_iterate_phdr)

# else

/* dl-support.c defines these and initializes them early on.  */
extern ElfW(Phdr) *_dl_phdr;
extern size_t _dl_phnum;

int
dl_iterate_phdr (int (*callback) (struct dl_phdr_info *info,
                                  size_t size, void *data), void *data)
{
  int ret = 0;

  /* The program's own entry needs the same serialization as the modules
     below: it is the one every unwind in a static program looks at.  */
  __UCLIBC_MUTEX_CONDITIONAL_LOCK(_dl_iterate_phdr_lock, 1);
  if (_dl_phnum != 0)
    {
      /* This entry describes this statically-linked program itself.  */
      struct dl_phdr_info info;
#if defined(__FRV_FDPIC__) || defined(__BFIN_FDPIC__) || defined(__SH_FDPIC__) || defined(__FDPIC__)
      info.dlpi_addr.map = NULL;
      info.dlpi_addr.got_value = NULL;
#elif defined(__DSBT__)
      info.dlpi_addr.map = NULL;
#else
      info.dlpi_addr = 0;
#endif
      info.dlpi_name = "";
      info.dlpi_phdr = _dl_phdr;
      info.dlpi_phnum = _dl_phnum;
      info.dlpi_adds = 0;
      info.dlpi_subs = 0;
      /* No easy access to TLS info on the static fallback path; report
         0 / NULL.  libsanitizer will skip TLS tracking for this entry,
         which is acceptable for a single statically linked program.  */
      info.dlpi_tls_modid = 0;
      info.dlpi_tls_data = NULL;
      ret = (*callback) (&info, sizeof (struct dl_phdr_info), data);
    }
  /* Then invoke callback on loaded modules, if any; the lock is
     recursive.  */
  if (ret == 0)
    ret = __dl_iterate_phdr (callback, data);
  __UCLIBC_MUTEX_CONDITIONAL_UNLOCK(_dl_iterate_phdr_lock, 1);
  return ret;
}

# endif
#endif
