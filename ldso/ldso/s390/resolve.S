/*
 * s390 (64-bit) lazy binding trampoline.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 *
 * Based on glibc/sysdeps/s390/s390-64/dl-trampoline.S
 *
 * The PLT0 stub has stored the relocation offset (byte offset into
 * .rela.plt) at 56(%r15) and the link map (GOT[1]) at 48(%r15) of the
 * caller's register save area before jumping here.  The argument
 * registers %r2-%r6 and %f0, %f2, %f4, %f6 must be preserved.
 * %r6 is call-saved, so it is preserved by _dl_linux_resolver anyway.
 */

	.text
	.globl	_dl_linux_resolve
	.type	_dl_linux_resolve,@function
	.align	4
_dl_linux_resolve:
	.cfi_startproc
	stmg	%r2,%r5,16(%r15)	/* save argument registers */
	stg	%r14,112(%r15)
	.cfi_offset %r14,-48
	std	%f0,128(%r15)		/* save fp argument registers */
	std	%f2,136(%r15)
	std	%f4,144(%r15)
	std	%f6,152(%r15)
	lgr	%r0,%r15		/* create stack frame */
	aghi	%r15,-160
	.cfi_adjust_cfa_offset 160
	stg	%r0,0(%r15)
	lg	%r2,208(%r15)		/* link map (48 + 160) */
	lg	%r3,216(%r15)		/* relocation offset (56 + 160) */
	brasl	%r14,_dl_linux_resolver
	lgr	%r1,%r2			/* function address returned in %r2 */
	aghi	%r15,160		/* remove stack frame */
	.cfi_adjust_cfa_offset -160
	ld	%f0,128(%r15)		/* restore fp argument registers */
	ld	%f2,136(%r15)
	ld	%f4,144(%r15)
	ld	%f6,152(%r15)
	lg	%r14,112(%r15)		/* restore return address */
	.cfi_restore %r14
	lmg	%r2,%r5,16(%r15)	/* restore argument registers */
	br	%r1			/* jump to the resolved function */
	.cfi_endproc
	.size	_dl_linux_resolve,.-_dl_linux_resolve
