/*
 * Lazy binding trampoline for hppa
 * Ported from GNU libc
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

/* Copyright (C) 1995-2025 Free Software Foundation, Inc.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library.  If not, see
   <https://www.gnu.org/licenses/>.  */

#include <features.h>

/* The PLT stub enters here with
	%r19 = byte offset of the R_PARISC_IPLT reloc in .rela.plt
	%r20 = &got[-2]: got[1] is the struct elf_resolve *
	%r21 = gp of _dl_linux_resolver, from got[-1]
	%rp  = return address into the caller
   and the arguments of the real call in %r26-%r23, %fr4-%fr7, %r28
   (the address for a returned struct) and %r29 (the static chain).
   Keep those, have _dl_linux_resolver bind the PLT slot, and enter the
   function through it, with its gp in %r19.  */

	.text
	.align	4
	/* Never executed.  __canonicalize_funcptr_for_compare in libgcc
	   binds a lazy PLT slot by calling the function this branches to
	   as fixup (struct link_map *, reloc offset), and looks for it
	   right before the trampoline.  */
	bl	_dl_linux_resolver, %r0
	.globl	_dl_linux_resolve
	.type	_dl_linux_resolve,@function
_dl_linux_resolve:
	.PROC
	.CALLINFO FRAME=128,CALLS,SAVE_RP,ENTRY_GR=3
	.ENTRY
	stw	%rp, -20(%sp)
	stw	%r29, -16(%sp)
	stw	%r26, -36(%sp)
	stw	%r25, -40(%sp)
	stw	%r24, -44(%sp)
	stw	%r23, -48(%sp)

	/* Build a call frame, saving %r28 at its bottom.  */
	copy	%sp, %r1
	stwm	%r28, 128(%sp)
	stw	%r1, -4(%sp)
	stw	%r21, -32(%sp)

	/* The frame above has no room for these.  */
	ldo	-56(%sp), %r1
	fstd,ma	%fr4, -8(%r1)
	fstd,ma	%fr5, -8(%r1)
	fstd,ma	%fr6, -8(%r1)
	fstd,ma	%fr7, -8(%r1)

	ldw	12(%r20), %r26		/* got[1]: the module */
	copy	%r19, %r25		/* reloc offset */
	bl	_dl_linux_resolver, %rp
	copy	%r21, %r19		/* gp of the resolver */

	/* The bound PLT slot: entry point and gp.  */
	ldw	0(%ret0), %r22
	ldw	4(%ret0), %r19

	ldo	-56(%sp), %r1
	fldd,ma	-8(%r1), %fr4
	fldd,ma	-8(%r1), %fr5
	fldd,ma	-8(%r1), %fr6
	fldd,ma	-8(%r1), %fr7

	ldwm	-128(%sp), %r28
	ldw	-16(%sp), %r29
	ldw	-36(%sp), %r26
	ldw	-40(%sp), %r25
	ldw	-44(%sp), %r24
	ldw	-48(%sp), %r23

	/* Jump to the function, returning to the caller.  */
	bv	%r0(%r22)
	ldw	-20(%sp), %rp
	.EXIT
	.PROCEND
	.size	_dl_linux_resolve, . - _dl_linux_resolve
