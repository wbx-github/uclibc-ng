/*
 * __tls_get_offset for s390 (64-bit).
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 *
 * The s390 ABI uses __tls_get_offset instead of __tls_get_addr for
 * the general and local dynamic TLS models.  It is called with the
 * GOT pointer in %r12 and the offset of the tls_index structure
 * relative to the GOT in %r2.  It returns the offset of the variable
 * relative to the thread pointer.
 */

#include <features.h>

#if defined __UCLIBC_HAS_TLS__

	.text
	.globl	__tls_get_offset
	.type	__tls_get_offset,@function
	.align	4
__tls_get_offset:
	.cfi_startproc
	stmg	%r14,%r15,112(%r15)
	.cfi_offset %r14,-48
	.cfi_offset %r15,-40
	aghi	%r15,-160
	.cfi_adjust_cfa_offset 160
	la	%r2,0(%r2,%r12)		/* tls_index pointer */
	brasl	%r14,__tls_get_addr
	ear	%r0,%a0			/* thread pointer */
	sllg	%r0,%r0,32
	ear	%r0,%a1
	sgr	%r2,%r0			/* return offset from thread pointer */
	lmg	%r14,%r15,272(%r15)
	.cfi_restore %r15
	.cfi_restore %r14
	.cfi_def_cfa_offset 160
	br	%r14
	.cfi_endproc
	.size	__tls_get_offset,.-__tls_get_offset

#endif
