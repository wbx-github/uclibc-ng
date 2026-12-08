/* Wrapper around clone system call.  PowerPC64 (ELFv2) version.
   Copyright (C) 1997-2018 Free Software Foundation, Inc.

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

#include <features.h>
#define _ERRNO_H	1
#include <bits/errno.h>
#include <sysdep.h>

/* int [r3] clone(int (*fn)(void *arg) [r3], void *child_stack [r4],
		  int flags [r5], void *arg [r6], void *parent_tid [r7],
		  void *tls [r8], void *child_tid [r9]); */

#ifdef __NR_clone
ENTRY (__clone)
	/* Check for child_stack == NULL || fn == NULL.  */
	cmpdi	cr0,r4,0
	cmpdi	cr1,r3,0
	cror	cr0*4+eq,cr1*4+eq,cr0*4+eq
	beq-	cr0,.Lbadargs

	/* Save some regs in the "red zone".  */
	std	r29,-24(r1)
	std	r30,-16(r1)
	std	r31,-8(r1)
	cfi_offset(r29,-24)
	cfi_offset(r30,-16)
	cfi_offset(r31,-8)

	/* Set up stack frame for child.  */
	clrrdi	r4,r4,4
	li	r0,0
	stdu	r0,-FRAME_MIN_SIZE_PARM(r4)

	/* Save fn, args, stack across syscall.  */
	mr	r30,r3			/* Function in r30.  */
	mr	r31,r6			/* Argument in r31.  */

	/* 'flags' argument is first parameter to clone syscall.
	   Second is the stack pointer, already in r4.  */
	mr	r3,r5
	/* Move the parent_tid, child_tid and tls arguments. */
	mr	r5,r7
	mr	r6,r8
	mr	r7,r9

	/* End FDE now, because in the child the unwind info will be
	   wrong.  */
	cfi_endproc

	/* Do the call.  */
	DO_CALL (__NR_clone)

	/* Check for child process.  */
	cmpdi	cr1,r3,0
	crandc	cr1*4+eq,cr1*4+eq,cr0*4+so
	bne-	cr1,.Lparent		/* The '-' is to minimise the race.  */

	/* Child: call fn(arg).  r2 still is our TOC pointer.  */
	std	r2,FRAME_TOC_SAVE(r1)
	mr	r12,r30
	mtctr	r12
	mr	r3,r31
	bctrl
	ld	r2,FRAME_TOC_SAVE(r1)

	/* Exit the thread with result from procedure.  */
	DO_CALL (__NR_exit)
	/* not reached */
	trap

	cfi_startproc
.Lbadargs:
	li	r3,EINVAL
	TAIL_CALL_SYSCALL_ERROR

.Lparent:
	/* Parent.  Restore registers & return.  */
	ld	r29,-24(r1)
	ld	r30,-16(r1)
	ld	r31,-8(r1)
	PSEUDO_RET
END (__clone)

weak_alias(__clone, clone)
#endif
