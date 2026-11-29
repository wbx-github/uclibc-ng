/*
 * libc/sysdeps/linux/bfin/clone.c -- `clone' syscall for linux/blackfin
 *
 * Copyright (C) 2000-2006 Erik Andersen <andersen@uclibc.org>
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include <sched.h>
#include <errno.h>
#include <stdarg.h>
#include <sys/syscall.h>

int
clone (int (*fn)(void *arg), void *child_stack, int flags, void *arg, ...)
{
	long rval = -1;
	int *ptid = NULL, *ctid = NULL;
	void *tls = NULL;
	va_list ap;

	va_start(ap, arg);
	/* Read only the arguments flags asks for: LinuxThreads passes none. */
	if (flags & (CLONE_PARENT_SETTID | CLONE_SETTLS | CLONE_CHILD_SETTID
		     | CLONE_CHILD_CLEARTID)) {
		ptid = va_arg(ap, int *);
		if (flags & (CLONE_SETTLS | CLONE_CHILD_SETTID
			     | CLONE_CHILD_CLEARTID)) {
			tls = va_arg(ap, void *);
			if (flags & (CLONE_CHILD_SETTID | CLONE_CHILD_CLEARTID))
				ctid = va_arg(ap, int *);
		}
	}
	va_end(ap);

	if (fn && child_stack) {

		__asm__ __volatile__ (
			"excpt 0;"	/* Call sys_clone */
			"cc = r0 == 0;"
			"if !cc jump 1f;"	/* if (rval != 0) skip to parent */
			"r0 = %4;"
			"p0 = %5;"
			"fp = 0;"
#ifdef __BFIN_FDPIC__
			"p1 = [p0];"
			"p3 = [p0 + 4];"
			"call (p1);"	/* Call cloned function */
#else
			"call (p0);"	/* Call cloned function */
#endif
			"p0 = %6;"
			"excpt 0;"	/* Call sys_exit */
			"1: nop;"
			: "=q0" (rval)
			: "qA" (__NR_clone), "q1" (child_stack), "q0" (flags), "a" (arg), "a" (fn), "i" (__NR_exit),
			  "q2" (ptid), "q3" (ctid), "q4" (tls)
			: "CC");
		if ((unsigned long) rval >= -4095UL) {
			__set_errno(-rval);
			rval = -1;
		}
	} else
		__set_errno(EINVAL);

	return rval;
}
