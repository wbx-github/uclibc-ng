/* Install given context.  s390 (64-bit) version.
   Copyright (C) 2001-2016 Free Software Foundation, Inc.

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

#include "ucontext_i.h"

/*  int __setcontext (const ucontext_t *ucp)

  Restores the machine context in UCP and thereby resumes execution
  in that context.

  This implementation is intended to be used for *synchronous* context
  switches only.  Therefore, it does not have to restore anything
  other than the PRESERVED state.  The access registers (thread
  pointer) are not restored.

  The system call "svc <nr>" is used, it leaves %r1 untouched.  */

ENTRY(__setcontext)
	lgr	%r1,%r2
.Lsetcontext:

	/* rt_sigprocmask (SIG_SETMASK, &ucp->uc_sigmask, NULL, _NSIG8).  */
	lghi	%r2,SIG_SETMASK
	la	%r3,SC_MASK(%r1)
	slgr	%r4,%r4
	lghi	%r5,_NSIG8
	svc	SYS_ify(rt_sigprocmask)
	lghi	%r3,-4095
	clgr	%r2,%r3
	jgnl	SYSCALL_ERROR

	/* Load fpu context.  */
	lfpc	SC_FPC(%r1)
	ld	%f0,SC_FPRS(%r1)
	ld	%f1,SC_FPRS+8(%r1)
	ld	%f2,SC_FPRS+16(%r1)
	ld	%f3,SC_FPRS+24(%r1)
	ld	%f4,SC_FPRS+32(%r1)
	ld	%f5,SC_FPRS+40(%r1)
	ld	%f6,SC_FPRS+48(%r1)
	ld	%f7,SC_FPRS+56(%r1)
	ld	%f8,SC_FPRS+64(%r1)
	ld	%f9,SC_FPRS+72(%r1)
	ld	%f10,SC_FPRS+80(%r1)
	ld	%f11,SC_FPRS+88(%r1)
	ld	%f12,SC_FPRS+96(%r1)
	ld	%f13,SC_FPRS+104(%r1)
	ld	%f14,SC_FPRS+112(%r1)
	ld	%f15,SC_FPRS+120(%r1)

	/* Load general purpose registers (%r1 is loaded last by lmg).  */
	lmg	%r0,%r15,SC_GPRS(%r1)

	/* Return.  */
	br	%r14
END(__setcontext)

weak_alias (__setcontext, setcontext)

/* Helper for makecontext: makecontext sets up %r14 of the new context
   to point here, %r8 to the function to call and %r9 to uc_link.
   The arguments of the function are already in %r2-%r6 and on the
   stack.  */
ENTRY(__start_context)
	/* Mark r14 as undefined in order to stop unwinding here.  */
	cfi_undefined (%r14)
	basr	%r14,%r8

	/* The function returned, continue with uc_link.  */
	ltgr	%r1,%r9
	jz	2f
	/* If setcontext fails, exit with its return value.  */
	larl	%r14,3f
	j	.Lsetcontext

	/* uc_link is NULL, exit the thread.  */
2:	lghi	%r2,0
3:	brasl	%r14,HIDDEN_JUMPTARGET(exit)
	/* The 'exit' call should never return.  */
	.word	0
END(__start_context)
	.hidden	__start_context
