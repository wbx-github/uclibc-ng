/* longjmp for PowerPC64 (ELFv2).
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

/* See setjmp.S: VMX loads, VSX only for a misaligned jmp_buf.  */
#ifdef __ALTIVEC__
# define REST_VR(n)	lvx	n,0,r5; addi r5,r5,16
# ifdef __VSX__
#  define REST_VR_UNALIGNED(n)	lxvd2x	32+n,0,r5; addi r5,r5,16
# endif
#endif

/* void __longjmp (__jmp_buf env, int val)  */
ENTRY_TOCLESS (__longjmp)
#ifdef REST_VR
	lwz	r5,((JB_VRSAVE*8))(r3)	/* 32-bit VRSAVE.  */
	mtspr	VRSAVE,r5
	addi	r5,r3,(JB_VRS*8)
# ifdef REST_VR_UNALIGNED
	andi.	r6,r5,15
	bne-	.Lrest_vr_unaligned
# endif
	REST_VR(20)
	REST_VR(21)
	REST_VR(22)
	REST_VR(23)
	REST_VR(24)
	REST_VR(25)
	REST_VR(26)
	REST_VR(27)
	REST_VR(28)
	REST_VR(29)
	REST_VR(30)
	REST_VR(31)
# ifdef REST_VR_UNALIGNED
	b	.Lrest_vr_done
.Lrest_vr_unaligned:
	REST_VR_UNALIGNED(20)
	REST_VR_UNALIGNED(21)
	REST_VR_UNALIGNED(22)
	REST_VR_UNALIGNED(23)
	REST_VR_UNALIGNED(24)
	REST_VR_UNALIGNED(25)
	REST_VR_UNALIGNED(26)
	REST_VR_UNALIGNED(27)
	REST_VR_UNALIGNED(28)
	REST_VR_UNALIGNED(29)
	REST_VR_UNALIGNED(30)
	REST_VR_UNALIGNED(31)
.Lrest_vr_done:
# endif
#endif
	ld	r1,(JB_GPR1*8)(r3)
	ld	r2,(JB_GPR2*8)(r3)
	/* The caller of setjmp may reload its TOC pointer from the TOC save
	   slot of its frame after the call (the call went through a PLT
	   stub).  That slot can be below the stack pointer at the time of
	   the longjmp and may have been overwritten since, so restore it
	   (glibc bug 269).  */
	std	r2,FRAME_TOC_SAVE(r1)
	ld	r0,(JB_LR*8)(r3)
	ld	r14,((JB_GPRS+0)*8)(r3)
FP(	lfd	fp14,((JB_FPRS+0)*8)(r3))
	ld	r15,((JB_GPRS+1)*8)(r3)
FP(	lfd	fp15,((JB_FPRS+1)*8)(r3))
	ld	r16,((JB_GPRS+2)*8)(r3)
FP(	lfd	fp16,((JB_FPRS+2)*8)(r3))
	ld	r17,((JB_GPRS+3)*8)(r3)
FP(	lfd	fp17,((JB_FPRS+3)*8)(r3))
	ld	r18,((JB_GPRS+4)*8)(r3)
FP(	lfd	fp18,((JB_FPRS+4)*8)(r3))
	ld	r19,((JB_GPRS+5)*8)(r3)
FP(	lfd	fp19,((JB_FPRS+5)*8)(r3))
	ld	r20,((JB_GPRS+6)*8)(r3)
FP(	lfd	fp20,((JB_FPRS+6)*8)(r3))
	mtlr	r0
	ld	r21,((JB_GPRS+7)*8)(r3)
FP(	lfd	fp21,((JB_FPRS+7)*8)(r3))
	ld	r22,((JB_GPRS+8)*8)(r3)
FP(	lfd	fp22,((JB_FPRS+8)*8)(r3))
	lwz	r5,((JB_CR*8)+4)(r3)	/* 32-bit CR.  */
	ld	r23,((JB_GPRS+9)*8)(r3)
FP(	lfd	fp23,((JB_FPRS+9)*8)(r3))
	ld	r24,((JB_GPRS+10)*8)(r3)
FP(	lfd	fp24,((JB_FPRS+10)*8)(r3))
	ld	r25,((JB_GPRS+11)*8)(r3)
FP(	lfd	fp25,((JB_FPRS+11)*8)(r3))
	mtcrf	0xFF,r5
	ld	r26,((JB_GPRS+12)*8)(r3)
FP(	lfd	fp26,((JB_FPRS+12)*8)(r3))
	ld	r27,((JB_GPRS+13)*8)(r3)
FP(	lfd	fp27,((JB_FPRS+13)*8)(r3))
	ld	r28,((JB_GPRS+14)*8)(r3)
FP(	lfd	fp28,((JB_FPRS+14)*8)(r3))
	ld	r29,((JB_GPRS+15)*8)(r3)
FP(	lfd	fp29,((JB_FPRS+15)*8)(r3))
	ld	r30,((JB_GPRS+16)*8)(r3)
FP(	lfd	fp30,((JB_FPRS+16)*8)(r3))
	ld	r31,((JB_GPRS+17)*8)(r3)
FP(	lfd	fp31,((JB_FPRS+17)*8)(r3))
	mr	r3,r4
	blr
END (__longjmp)
libc_hidden_def (__longjmp)
