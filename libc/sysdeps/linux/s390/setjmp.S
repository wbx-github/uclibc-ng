/* setjmp for s390 (64-bit).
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
#include <jmpbuf-offsets.h>

	/* int setjmp (jmp_buf env) */
ENTRY (setjmp)
	lghi	%r3,1			/* second argument of one */
	j	.Lsigsetjmp		/* branch relative to __sigsetjmp */
END (setjmp)

	/* int _setjmp (jmp_buf env) */
ENTRY (_setjmp)
	slgr	%r3,%r3			/* second argument of zero */
	j	.Lsigsetjmp		/* branch relative to __sigsetjmp */
END (_setjmp)
libc_hidden_def (_setjmp)

	/* int __sigsetjmp (jmp_buf env, int savemask) */
ENTRY (__sigsetjmp)
.Lsigsetjmp:
	stmg	%r6,%r15,__JB_GPR6(%r2)	/* store registers in jmp_buf */
	std	%f8,__JB_FPR8(%r2)
	std	%f9,__JB_FPR9(%r2)
	std	%f10,__JB_FPR10(%r2)
	std	%f11,__JB_FPR11(%r2)
	std	%f12,__JB_FPR12(%r2)
	std	%f13,__JB_FPR13(%r2)
	std	%f14,__JB_FPR14(%r2)
	std	%f15,__JB_FPR15(%r2)
	/* __sigjmp_save (env, savemask) does a tail return to our caller.  */
	jg	__sigjmp_save
END (__sigsetjmp)
hidden_def (__sigsetjmp)
