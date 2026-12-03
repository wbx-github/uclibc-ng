/*
 * Lazy binding trampoline for alpha
 * Ported from GNU libc
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

/* Copyright (C) 1996-2025 Free Software Foundation, Inc.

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

/* The secure PLT header enters here with
	$27 = _dl_linux_resolve, from .got.plt[0]
	$28 = struct elf_resolve *, from .got.plt[1]
	$25 = byte offset of the R_ALPHA_JMP_SLOT reloc in .rela.plt
	$26 = return address into the caller
   and the arguments of the real call in $16-$21 and $f16-$f21.  Keep
   those, have _dl_linux_resolver fill in the .got.plt slot, and enter
   the function with its address in $27, as the calling convention
   wants.  */

#define FRAMESIZE	14*8

	.text
	.set	noat
	.globl	_dl_linux_resolve
	.hidden	_dl_linux_resolve
	.type	_dl_linux_resolve, @function
	.align	4
	.ent	_dl_linux_resolve
_dl_linux_resolve:
	.frame	$30, FRAMESIZE, $26, 0
	.mask	0x4000000, -FRAMESIZE
	.fmask	0x003f0000, -FRAMESIZE+8*8
	lda	$30, -FRAMESIZE($30)
	stq	$26, 0*8($30)
	stq	$16, 2*8($30)
	stq	$17, 3*8($30)
	stq	$18, 4*8($30)
	stq	$19, 5*8($30)
	stq	$20, 6*8($30)
	stq	$21, 7*8($30)
	stt	$f16, 8*8($30)
	stt	$f17, 9*8($30)
	stt	$f18, 10*8($30)
	stt	$f19, 11*8($30)
	stt	$f20, 12*8($30)
	stt	$f21, 13*8($30)
	.prologue 0
	br	$29, 1f
1:	ldgp	$29, 0($29)
	mov	$28, $16
	mov	$25, $17
	bsr	$26, _dl_linux_resolver	!samegp
	mov	$0, $27
	ldq	$26, 0*8($30)
	ldq	$16, 2*8($30)
	ldq	$17, 3*8($30)
	ldq	$18, 4*8($30)
	ldq	$19, 5*8($30)
	ldq	$20, 6*8($30)
	ldq	$21, 7*8($30)
	ldt	$f16, 8*8($30)
	ldt	$f17, 9*8($30)
	ldt	$f18, 10*8($30)
	ldt	$f19, 11*8($30)
	ldt	$f20, 12*8($30)
	ldt	$f21, 13*8($30)
	lda	$30, FRAMESIZE($30)
	jmp	$31, ($27), 0
	.end	_dl_linux_resolve
	.size	_dl_linux_resolve, . - _dl_linux_resolve
