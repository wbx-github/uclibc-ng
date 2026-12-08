/* Save current context.  s390 (64-bit) version.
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

/*  int __getcontext (ucontext_t *ucp)

  Saves the machine context in UCP such that when it is activated,
  it appears as if __getcontext() returned again.

  This implementation is intended to be used for *synchronous* context
  switches only.  Therefore, it does not have to save anything
  other than the PRESERVED state.

  The system call "svc <nr>" is used, it leaves %r1 untouched.  */

ENTRY(__getcontext)
	lgr	%r1,%r2

	/* rt_sigprocmask (SIG_BLOCK, NULL, &ucp->uc_sigmask, _NSIG8).  */
	lghi	%r2,SIG_BLOCK
	slgr	%r3,%r3
	la	%r4,SC_MASK(%r1)
	lghi	%r5,_NSIG8
	svc	SYS_ify(rt_sigprocmask)
	lghi	%r3,-4095
	clgr	%r2,%r3
	jgnl	SYSCALL_ERROR

	/* Store fpu context.  */
	stfpc	SC_FPC(%r1)
	std	%f0,SC_FPRS(%r1)
	std	%f1,SC_FPRS+8(%r1)
	std	%f2,SC_FPRS+16(%r1)
	std	%f3,SC_FPRS+24(%r1)
	std	%f4,SC_FPRS+32(%r1)
	std	%f5,SC_FPRS+40(%r1)
	std	%f6,SC_FPRS+48(%r1)
	std	%f7,SC_FPRS+56(%r1)
	std	%f8,SC_FPRS+64(%r1)
	std	%f9,SC_FPRS+72(%r1)
	std	%f10,SC_FPRS+80(%r1)
	std	%f11,SC_FPRS+88(%r1)
	std	%f12,SC_FPRS+96(%r1)
	std	%f13,SC_FPRS+104(%r1)
	std	%f14,SC_FPRS+112(%r1)
	std	%f15,SC_FPRS+120(%r1)

	/* Store general purpose registers.  %r2 is 0 after the successful
	   system call, so a later setcontext returns 0 from here.  */
	stmg	%r0,%r15,SC_GPRS(%r1)

	/* Store access registers.  */
	stam	%a0,%a15,SC_ACRS(%r1)

	/* Return zero.  */
	lghi	%r2,0
	br	%r14
END(__getcontext)

weak_alias (__getcontext, getcontext)
