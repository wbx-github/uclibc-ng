/* longjmp for s390 (64-bit).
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

	/* void __longjmp (__jmp_buf env, int val) */
ENTRY (__longjmp)
	lgr	%r1,%r2			/* env */
	lgfr	%r2,%r3			/* return value */
	ltgr	%r2,%r2
	jne	1f
	lghi	%r2,1			/* never return 0 */
1:
	ld	%f8,__JB_FPR8(%r1)
	ld	%f9,__JB_FPR9(%r1)
	ld	%f10,__JB_FPR10(%r1)
	ld	%f11,__JB_FPR11(%r1)
	ld	%f12,__JB_FPR12(%r1)
	ld	%f13,__JB_FPR13(%r1)
	ld	%f14,__JB_FPR14(%r1)
	ld	%f15,__JB_FPR15(%r1)
	lmg	%r6,%r15,__JB_GPR6(%r1)	/* restore registers */
	br	%r14			/* return to setjmp caller */
END (__longjmp)
libc_hidden_def (__longjmp)
