/* Copyright (C) 2001-2016 Free Software Foundation, Inc.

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

/* clone() is even more special than fork() as it mucks with stacks
   and invokes a function in the right context after its all over.  */

#include <sysdep.h>
#define _ERRNO_H	1
#include <bits/errno.h>

/* int clone(int (*fn)(void *arg),            %r2
	     void *child_stack,               %r3
	     int flags,                       %r4
	     void *arg,                       %r5
	     pid_t *ptid,                     %r6
	     struct user_desc *tls,           160(%r15)
	     pid_t *ctid);                    168(%r15)

   The s390 kernel expects (CLONE_BACKWARDS2):
	     clone(child_stack, flags, ptid, ctid, tls)  in %r2-%r6.

   The function pointer and the argument are kept in %r1 and %r0, the
   system call is done with the "svc <nr>" form which leaves %r0 and %r1
   untouched, so the child finds them there.  */

	.text
ENTRY(__clone)
	/* Sanity check arguments & move registers.  */
	ltgr	%r1,%r2			/* no NULL function pointers */
	jz	.Leinval
	ltgr	%r3,%r3			/* no NULL stack pointers */
	jz	.Leinval
	stg	%r6,48(%r15)		/* save %r6, it is call-saved */
	cfi_offset (%r6, -112)
	lgr	%r0,%r5			/* move *arg out of the way */
	lgr	%r2,%r3			/* child_stack  -> 1st param */
	lgr	%r3,%r4			/* flags        -> 2nd param */
	lgr	%r4,%r6			/* parent_tid   -> 3rd param */
	lg	%r5,168(%r15)		/* child_tid    -> 4th param */
	lg	%r6,160(%r15)		/* tls          -> 5th param */
	svc	SYS_ify(clone)
	ltgr	%r2,%r2			/* check return code */
	jz	.Lthread_start
	lg	%r6,48(%r15)		/* restore %r6 */
	cfi_restore (%r6)
	jgm	SYSCALL_ERROR
	br	%r14
.Leinval:
	lghi	%r2,-EINVAL
	jg	SYSCALL_ERROR
END (__clone)

	.type	.Lthread_start,@function
.Lthread_start:
	cfi_startproc
	/* Mark r14 as undefined in order to stop unwinding here.  */
	cfi_undefined (%r14)
	/* fn is in %r1, arg in %r0.  */
	aghi	%r15,-160		/* make room on the stack for the save area */
	xc	0(8,%r15),0(%r15)	/* clear back chain */
	lgr	%r2,%r0			/* load argument */
	basr	%r14,%r1		/* jump to fn */
	/* We are done, pass the return value through %r2.  */
	svc	SYS_ify(exit)
	cfi_endproc
	.size	.Lthread_start, .-.Lthread_start

libc_hidden_def (__clone)
weak_alias (__clone, clone)
