/*
 * Architecture specific code used by dl-startup.c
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

/* The kernel enters with $sp pointing at argc.  _dl_start returns the
   user entry point; the user's _start takes the finalizer in $0 and,
   like any alpha function, its own address in $27.

   When ld.so runs as a command, _dl_skip_args words have to come off
   the front of argv.  The stack pointer has to stay 16-byte aligned, so
   instead of moving it, store the smaller argc and slide the rest of
   argv, envp and the auxiliary vector down over the skipped words.  */
__asm__(
"	.text\n"
"	.globl	_start\n"
"	.type	_start, @function\n"
"	.ent	_start\n"
"_start:\n"
"	.frame	$31, 0, $31, 0\n"
"	br	$29, 0f\n"
"0:	ldgp	$29, 0($29)\n"
"	.prologue 0\n"
"	mov	$30, $16\n"
"	bsr	$26, _dl_start		!samegp\n"
"	.end	_start\n"
"	.size	_start, . - _start\n"
"	/* FALLTHRU */\n"
"	.globl	_dl_start_user\n"
"	.type	_dl_start_user, @function\n"
"	.ent	_dl_start_user\n"
"_dl_start_user:\n"
"	.frame	$31, 0, $31, 0\n"
"	.prologue 0\n"
"	/* Save the user entry point address in s0.  */\n"
"	mov	$0, $9\n"
"	br	$29, 5f\n"
"5:	ldgp	$29, 0($29)\n"
"	/* See if we were run as a command with the executable\n"
"	   file name as an extra leading argument.  */\n"
"	ldah	$1, _dl_skip_args($29)	!gprelhigh\n"
"	ldq	$1, _dl_skip_args($1)	!gprellow\n"
"	beq	$1, 4f\n"
"	ldq	$2, 0($30)\n"
"	subq	$2, $1, $2\n"
"	stq	$2, 0($30)\n"
"	s8addq	$1, $30, $3\n"
"	addq	$3, 8, $3\n"
"	addq	$30, 8, $4\n"
"	/* argv, up to and including its NULL.  */\n"
"1:	ldq	$2, 0($3)\n"
"	addq	$3, 8, $3\n"
"	stq	$2, 0($4)\n"
"	addq	$4, 8, $4\n"
"	bne	$2, 1b\n"
"	/* envp, up to and including its NULL.  */\n"
"2:	ldq	$2, 0($3)\n"
"	addq	$3, 8, $3\n"
"	stq	$2, 0($4)\n"
"	addq	$4, 8, $4\n"
"	bne	$2, 2b\n"
"	/* auxv, up to and including AT_NULL.  */\n"
"3:	ldq	$2, 0($3)\n"
"	ldq	$5, 8($3)\n"
"	addq	$3, 16, $3\n"
"	stq	$2, 0($4)\n"
"	stq	$5, 8($4)\n"
"	addq	$4, 16, $4\n"
"	bne	$2, 3b\n"
"4:	/* Pass our finalizer function to the user in $0.  */\n"
"	ldah	$0, _dl_fini($29)	!gprelhigh\n"
"	lda	$0, _dl_fini($0)	!gprellow\n"
"	/* Jump to the user's entry point.  */\n"
"	mov	$9, $27\n"
"	jmp	$31, ($9)\n"
"	.end	_dl_start_user\n"
"	.size	_dl_start_user, . - _dl_start_user\n"
"	.previous\n"
);

/* Get a pointer to the argv array.  On many platforms this can be just
 * the address of the first argument, on other platforms we need to
 * do something a little more subtle here.  */
#define GET_ARGV(ARGVP, ARGS) ARGVP = (((unsigned long *) ARGS) + 1)

/* Calls to functions that are not hidden go through the GOT, which is
 * not relocated yet.  */
#define NO_FUNCS_BEFORE_BOOTSTRAP

/* ld.so is linked with -Bsymbolic, but a GOT entry can still come out
 * as GLOB_DAT or REFQUAD against a local symbol.  Avoid a switch
 * statement: its table could need relocating itself.  */
#define ARCH_NEEDS_BOOTSTRAP_RELOCS

static __always_inline
void PERFORM_BOOTSTRAP_RELOC(ELF_RELOC *rpnt, ElfW(Addr) *reloc_addr,
	ElfW(Addr) symbol_addr, ElfW(Addr) load_addr, ElfW(Sym) *sym)
{
	unsigned long r_type = ELF_R_TYPE(rpnt->r_info);

	(void) sym;
	if (r_type == R_ALPHA_RELATIVE)
		elf_machine_store_unaligned(reloc_addr,
			elf_machine_load_unaligned(reloc_addr) + load_addr);
	else if (r_type == R_ALPHA_GLOB_DAT || r_type == R_ALPHA_JMP_SLOT)
		*reloc_addr = symbol_addr + rpnt->r_addend;
	else if (r_type == R_ALPHA_REFQUAD)
		elf_machine_store_unaligned(reloc_addr,
			symbol_addr + rpnt->r_addend);
	else if (r_type != R_ALPHA_NONE)
		_dl_exit(1);
}
