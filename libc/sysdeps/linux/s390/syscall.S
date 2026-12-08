/* Copyright (C) 2000-2016 Free Software Foundation, Inc.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; if not, see
   <http://www.gnu.org/licenses/>.  */

#include <sysdep.h>

/* long syscall (long nr, ...)
   The system call number is in %r2, the arguments in %r3-%r6 and
   160(%r15), 168(%r15).  The kernel wants the number in %r1 and the
   arguments in %r2-%r7.  %r6 and %r7 are call-saved.  */

ENTRY (syscall)
	stmg	%r6,%r7,48(%r15)	/* save call-saved registers */
	cfi_offset (%r6, -112)
	cfi_offset (%r7, -104)
	lgr	%r1,%r2			/* move syscall number */
	lgr	%r2,%r3			/* first parameter */
	lgr	%r3,%r4			/* second parameter */
	lgr	%r4,%r5			/* third parameter */
	lgr	%r5,%r6			/* fourth parameter */
	lg	%r6,160(%r15)		/* fifth parameter */
	lg	%r7,168(%r15)		/* sixth parameter */
	svc	0
	lmg	%r6,%r7,48(%r15)	/* restore call-saved registers */
	cfi_restore (%r6)
	cfi_restore (%r7)
	lghi	%r4,-4095
	clgr	%r2,%r4
	jgnl	SYSCALL_ERROR
	br	%r14
END (syscall)
