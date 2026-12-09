/*
 * Architecture specific code used by dl-startup.c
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

/* The gp of the executable, for the jump to its entry point.  */
ElfW(Addr) _dl_ia64_main_gp attribute_hidden __attribute_used__;

/* The kernel enters with sp pointing 16 bytes below argc, and no gp.
   No C code runs before gp holds the gp of the loader: the run-time
   address of a label less its link-time offset from the gp.  Keep a
   copy in loc1, and pass &argc to _dl_start.

   The user's _start takes our finalizer in ret0, as a function
   descriptor, and computes its gp itself; enter it with the gp of the
   executable all the same.  */
__asm__(
"	.text\n"
"	.global	_start#\n"
"	.type	_start#, @function\n"
"	.proc	_start#\n"
"_start:\n"
"0:	{ .mii\n"
"	  .prologue\n"
"	  .save rp, r0\n"
"	  .body\n"
"	  .prologue\n"
"	  .save ar.pfs, r32\n"
"	  alloc loc0 = ar.pfs, 0, 3, 3, 0\n"
"	  .body\n"
"	  mov r2 = ip\n"
"	  addl r3 = @gprel(0b), r0\n"
"	  ;;\n"
"	}\n"
"	{ .mlx\n"
"	  sub gp = r2, r3\n"
"	  movl r8 = 0x9804c0270033f\n"	/* FPSR_DEFAULT */
"	  ;;\n"
"	}\n"
"	{ .mii\n"
"	  mov ar.fpsr = r8\n"
"	  sub loc1 = r2, r3\n"
"	  adds out0 = 16, sp\n"
"	}\n"
"	{ .bbb\n"
"	  br.call.sptk.many b0 = _dl_start#\n"
"	  ;;\n"
"	}\n"
"	.endp	_start#\n"
"	.size	_start#, . - _start#\n"
"	/* FALLTHRU */\n"
"	.global	_dl_start_user#\n"
"	.type	_dl_start_user#, @function\n"
"	.proc	_dl_start_user#\n"
"_dl_start_user:\n"
"	.prologue\n"
"	.save rp, r0\n"
"	.body\n"
"	.prologue\n"
"	.save ar.pfs, r32\n"
"	.body\n"
	/* Save the user entry point address in loc2.  */
"	mov	loc2 = ret0\n"
"	mov	gp = loc1\n"
"	;;\n"
	/* Pass our finalizer function to the user in ret0, and jump to
	   the user's entry point with the stack as the kernel left it.  */
"	addl	ret0 = @ltoff(@fptr(_dl_fini#)), gp\n"
"	addl	r3 = @gprel(_dl_ia64_main_gp#), gp\n"
"	mov	b6 = loc2\n"
"	;;\n"
"	ld8	ret0 = [ret0]\n"
"	ld8	gp = [r3]\n"
"	mov	b0 = r0\n"
"	mov	ar.pfs = loc0\n"
"	;;\n"
"	br.sptk.many b6\n"
"	;;\n"
"	.endp	_dl_start_user#\n"
"	.size	_dl_start_user#, . - _dl_start_user#\n"
"	.previous\n"
);

/* Get a pointer to the argv array.  On many platforms this can be just
 * the address of the first argument, on other platforms we need to
 * do something a little more subtle here.  */
#define GET_ARGV(ARGVP, ARGS) ARGVP = (((unsigned long *) ARGS) + 1)

/* Calls to functions that are not hidden go through the PLT, which is
 * not relocated yet.  */
#define NO_FUNCS_BEFORE_BOOTSTRAP

/* Record the gp of the executable for _dl_start_user.  */
#define START() do {							\
	_dl_ia64_main_gp = _dl_loaded_modules->dynamic_info[DT_PLTGOT];	\
	return _dl_elf_main;						\
} while (0)

/* ld.so is linked with -Bsymbolic, but binutils makes no function
 * descriptors of its own in a shared object: a function pointer to a
 * function of ld.so, even a static one, comes as R_IA64_FPTR64LSB
 * against a local dynamic symbol, and gets a descriptor from the boot
 * pool.  The rest are R_IA64_REL64LSB, which DT_RELACOUNT need not
 * cover entirely, and R_IA64_DIR64LSB.  Avoid a switch statement: its
 * table could need relocating itself.  */
#define ARCH_NEEDS_BOOTSTRAP_RELOCS

static __always_inline
void PERFORM_BOOTSTRAP_RELOC(ELF_RELOC *rpnt, ElfW(Addr) *reloc_addr,
	ElfW(Addr) symbol_addr, ElfW(Addr) load_addr, ElfW(Sym) *sym)
{
	unsigned long r_type = ELF_R_TYPE(rpnt->r_info);
	ElfW(Addr) value;
	ElfW(Addr) gp;

	if (r_type == R_IA64_REL64LSB) {
		*reloc_addr = load_addr + rpnt->r_addend;
		return;
	}
	if (r_type == R_IA64_NONE)
		return;

	/* An undefined weak symbol becomes zero.  */
	if (sym == NULL)
		symbol_addr = load_addr;
	else if (sym->st_shndx == SHN_UNDEF)
		symbol_addr = 0;
	value = symbol_addr ? symbol_addr + rpnt->r_addend : 0;

	if (r_type == R_IA64_DIR64LSB)
		*reloc_addr = value;
	else if (r_type == R_IA64_FPTR64LSB) {
		if (value) {
			__asm__("mov %0 = gp" : "=r" (gp));
			value = _dl_ia64_boot_make_fptr(value, gp);
		}
		*reloc_addr = value;
	} else
		_dl_exit(1);
}
