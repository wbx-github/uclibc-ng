/*
 * ioperm() for uClibc
 *
 * Copyright (C) 2000-2006 Erik Andersen <andersen@uclibc.org>
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include <sys/syscall.h>

/* Only x86 implements this syscall, see iopl.c */
#if defined __ARCH_USE_MMU__ && defined __NR_ioperm && \
	(defined __i386__ || defined __x86_64__)
#include <sys/io.h>
_syscall3(int, ioperm, unsigned long, from, unsigned long, num, int, turn_on)

#endif
