/* setjmp for PowerPC64 (ELFv2).
   Copyright (C) 1995-2018 Free Software Foundation, Inc.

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
#include <sysdep.h>
#include <jmpbuf-offsets.h>

#if defined __UCLIBC_HAS_FLOATS__ && ! defined __UCLIBC_HAS_SOFT_FLOAT__
# define FP(x...) x
#else
# define FP(x...)
#endif

/* The vector registers v20-v31 are callee-saved when the compiler may use
   them.  They are saved with plain VMX stores, so only AltiVec support is
   needed; stvx ignores the low four address bits, which is fine as the
   jmp_buf type is 16 byte aligned.  Should a jmp_buf end up misaligned
   anyway (e.g. in a packed structure), fall back to the VSX stores, which
   do not care about alignment.  */
#ifdef __ALTIVEC__
# define SAVE_VR(n)	stvx	n,0,r5; addi r5,r5,16
# ifdef __VSX__
#  define SAVE_VR_UNALIGNED(n)	stxvd2x	32+n,0,r5; addi r5,r5,16
# endif
#endif

/* All entry points are TOC-less: r2 still holds the caller's TOC pointer
   and is saved as is.  */

ENTRY_TOCLESS (setjmp)
	li	r4,1			/* Set second argument to 1.  */
	b	.Lsigsetjmp_body
END (setjmp)

ENTRY_TOCLESS (_setjmp)
	li	r4,0			/* Set second argument to 0.  */
	b	.Lsigsetjmp_body
END (_setjmp)
libc_hidden_def (_setjmp)

ENTRY_TOCLESS (__sigsetjmp)
.Lsigsetjmp_body:
	std	r1,(JB_GPR1*8)(r3)
	mflr	r0
	std	r2,(JB_GPR2*8)(r3)
	std	r14,((JB_GPRS+0)*8)(r3)
FP(	stfd	fp14,((JB_FPRS+0)*8)(r3))
	std	r0,(JB_LR*8)(r3)
	std	r15,((JB_GPRS+1)*8)(r3)
FP(	stfd	fp15,((JB_FPRS+1)*8)(r3))
	mfcr	r5
	std	r16,((JB_GPRS+2)*8)(r3)
FP(	stfd	fp16,((JB_FPRS+2)*8)(r3))
	stw	r5,((JB_CR*8)+4)(r3)	/* 32-bit CR.  */
	std	r17,((JB_GPRS+3)*8)(r3)
FP(	stfd	fp17,((JB_FPRS+3)*8)(r3))
	std	r18,((JB_GPRS+4)*8)(r3)
FP(	stfd	fp18,((JB_FPRS+4)*8)(r3))
	std	r19,((JB_GPRS+5)*8)(r3)
FP(	stfd	fp19,((JB_FPRS+5)*8)(r3))
	std	r20,((JB_GPRS+6)*8)(r3)
FP(	stfd	fp20,((JB_FPRS+6)*8)(r3))
	std	r21,((JB_GPRS+7)*8)(r3)
FP(	stfd	fp21,((JB_FPRS+7)*8)(r3))
	std	r22,((JB_GPRS+8)*8)(r3)
FP(	stfd	fp22,((JB_FPRS+8)*8)(r3))
	std	r23,((JB_GPRS+9)*8)(r3)
FP(	stfd	fp23,((JB_FPRS+9)*8)(r3))
	std	r24,((JB_GPRS+10)*8)(r3)
FP(	stfd	fp24,((JB_FPRS+10)*8)(r3))
	std	r25,((JB_GPRS+11)*8)(r3)
FP(	stfd	fp25,((JB_FPRS+11)*8)(r3))
	std	r26,((JB_GPRS+12)*8)(r3)
FP(	stfd	fp26,((JB_FPRS+12)*8)(r3))
	std	r27,((JB_GPRS+13)*8)(r3)
FP(	stfd	fp27,((JB_FPRS+13)*8)(r3))
	std	r28,((JB_GPRS+14)*8)(r3)
FP(	stfd	fp28,((JB_FPRS+14)*8)(r3))
	std	r29,((JB_GPRS+15)*8)(r3)
FP(	stfd	fp29,((JB_FPRS+15)*8)(r3))
	std	r30,((JB_GPRS+16)*8)(r3)
FP(	stfd	fp30,((JB_FPRS+16)*8)(r3))
	std	r31,((JB_GPRS+17)*8)(r3)
FP(	stfd	fp31,((JB_FPRS+17)*8)(r3))
#ifdef SAVE_VR
	mfspr	r5,VRSAVE
	stw	r5,((JB_VRSAVE*8))(r3)	/* 32-bit VRSAVE.  */
	addi	r5,r3,(JB_VRS*8)
# ifdef SAVE_VR_UNALIGNED
	andi.	r6,r5,15
	bne-	.Lsave_vr_unaligned
# endif
	SAVE_VR(20)
	SAVE_VR(21)
	SAVE_VR(22)
	SAVE_VR(23)
	SAVE_VR(24)
	SAVE_VR(25)
	SAVE_VR(26)
	SAVE_VR(27)
	SAVE_VR(28)
	SAVE_VR(29)
	SAVE_VR(30)
	SAVE_VR(31)
# ifdef SAVE_VR_UNALIGNED
	b	.Lsave_vr_done
.Lsave_vr_unaligned:
	SAVE_VR_UNALIGNED(20)
	SAVE_VR_UNALIGNED(21)
	SAVE_VR_UNALIGNED(22)
	SAVE_VR_UNALIGNED(23)
	SAVE_VR_UNALIGNED(24)
	SAVE_VR_UNALIGNED(25)
	SAVE_VR_UNALIGNED(26)
	SAVE_VR_UNALIGNED(27)
	SAVE_VR_UNALIGNED(28)
	SAVE_VR_UNALIGNED(29)
	SAVE_VR_UNALIGNED(30)
	SAVE_VR_UNALIGNED(31)
.Lsave_vr_done:
# endif
#endif
	/* Tail call __sigjmp_save (env, savemask) through its global entry
	   point, as r2 may not be our TOC pointer.  */
	bcl	20,31,1f
1:	mflr	r12
	addis	r12,r12,(__sigjmp_save-1b)@ha
	addi	r12,r12,(__sigjmp_save-1b)@l
	mtlr	r0
	mtctr	r12
	bctr
END (__sigsetjmp)
