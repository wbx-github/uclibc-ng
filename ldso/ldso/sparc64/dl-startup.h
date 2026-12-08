/*
 * Architecture specific code used by dl-startup.c
 * Ported from GNU libc
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

/* Copyright (C) 1997-2025 Free Software Foundation, Inc.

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

/* The kernel enters with argc at %sp + STACK_BIAS + 16*8, past the
   save area of one register window.  _dl_start returns the user entry
   point; the user's _start takes our finalizer in %g1.  */
__asm__(
"	.text\n"
"	.globl	_start\n"
"	.type	_start, @function\n"
"	.hidden	_start\n"
"	.align	32\n"
"_start:\n"
"	/* Make room for functions to drop their arguments.  */\n"
"	sub	%sp, 6*8, %sp\n"
"	/* Pass pointer to argument block to _dl_start.  */\n"
"	call	_dl_start\n"
"	 add	%sp, 2047+22*8, %o0\n"
"	.size	_start, . - _start\n"
"	/* FALLTHRU */\n"
"	.globl	_dl_start_user\n"
"	.type	_dl_start_user, @function\n"
"_dl_start_user:\n"
"	/* Load the GOT register.  */\n"
"1:	call	11f\n"
"	 sethi	%hi(_GLOBAL_OFFSET_TABLE_-(1b-.)), %l7\n"
"11:	or	%l7, %lo(_GLOBAL_OFFSET_TABLE_-(1b-.)), %l7\n"
"	add	%l7, %o7, %l7\n"
"	/* Save the user entry point address in %l0.  */\n"
"	mov	%o0, %l0\n"
"	/* Pass our finalizer function to the user in %g1.  */\n"
"	sethi	%hi(_dl_fini), %g1\n"
"	or	%g1, %lo(_dl_fini), %g1\n"
"	ldx	[%l7 + %g1], %g1\n"
"	/* Jump to the user's entry point and deallocate the extra stack\n"
"	   we got.  */\n"
"	jmp	%l0\n"
"	 add	%sp, 6*8, %sp\n"
"	.size	_dl_start_user, . - _dl_start_user\n"
"	.previous\n"
);

/* Get a pointer to the argv array.  On many platforms this can be just
 * the address of the first argument, on other platforms we need to
 * do something a little more subtle here.  */
#define GET_ARGV(ARGVP, ARGS) ARGVP = (((unsigned long *) ARGS) + 1)

/* Calls to functions that are not hidden must not need the GOT, which
 * is not relocated yet.  */
#define NO_FUNCS_BEFORE_BOOTSTRAP

/* ld.so is linked with -Bsymbolic, but a GOT entry can still come out
 * as GLOB_DAT or R_SPARC_64 against a global symbol.  Avoid a switch
 * statement: its table could need relocating itself.  */
#define ARCH_NEEDS_BOOTSTRAP_RELOCS

struct __sparc64_unaligned_quad {
	Elf64_Addr val;
} __attribute__((packed, may_alias));

static __always_inline
void PERFORM_BOOTSTRAP_RELOC(ELF_RELOC *rpnt, unsigned long *reloc_addr,
	unsigned long symbol_addr, ElfW(Addr) load_addr, ElfW(Sym) *sym)
{
	unsigned long r_type = SPARC64_R_TYPE(rpnt->r_info);

	/* An undefined weak symbol stays zero.  */
	if (sym != NULL && sym->st_shndx == SHN_UNDEF)
		symbol_addr = 0;

	if (r_type == R_SPARC_RELATIVE)
		*reloc_addr = load_addr + rpnt->r_addend;
	else if (r_type == R_SPARC_64 || r_type == R_SPARC_GLOB_DAT)
		*reloc_addr = symbol_addr + rpnt->r_addend;
	else if (r_type == R_SPARC_UA64)
		((struct __sparc64_unaligned_quad *) reloc_addr)->val =
			symbol_addr + rpnt->r_addend;
	else if (r_type != R_SPARC_NONE)
		_dl_exit(1);
}
