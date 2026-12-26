/*
 * iopl() for uClibc
 *
 * Copyright (C) 2000-2006 Erik Andersen <andersen@uclibc.org>
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include <sys/syscall.h>
/* Only x86 implements this syscall. Other architectures may define
   the number, but the kernel just returns ENOSYS. */
#if defined __ARCH_USE_MMU__ && defined __NR_iopl && \
	(defined __i386__ || defined __x86_64__)
#include <sys/io.h>
_syscall1(int, iopl, int, level)
#endif
