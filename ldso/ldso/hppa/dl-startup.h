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
ElfW(Addr) _dl_hppa_main_gp attribute_hidden __attribute_used__;

/* The kernel enters with argc in %r25 and argv in %r24, and no stack
   frame.  argc and argv do not sit next to %sp: the stack grows up,
   and they are below it, at argv - 4 upwards.  So pass &argc to
   _dl_start, and drop arguments when run as a command by lowering argc
   and moving argv, without touching the stack.

   No C code runs before %r19 holds the gp of the loader, which is
   DT_PLTGOT plus the load offset.  The load offset is the run-time
   address of _DYNAMIC less the link-time one, which binutils keeps in
   the first word of .got.

   The user's _start wants argc in %r25, argv in %r24 and our finalizer
   in %r23, as a plabel.  _dl_fini is local to the loader, so build its
   descriptor here.  */
__asm__(
"	.pushsection .text\n"
"	.globl	_start\n"
"	.type	_start,@function\n"
"_start:\n"
"	ldo	64(%sp),%sp\n"
"	stw	%r25,-40(%sp)\n"
"	stw	%r24,-44(%sp)\n"
	/* $PIC_pcrel$0 points 8 bytes past the current instruction,
	   like a branch reloc.  */
"	bl	0f,%r19\n"
"	addil	L'_DYNAMIC - ($PIC_pcrel$0 - 1),%r19\n"
"0:	ldo	R'_DYNAMIC - ($PIC_pcrel$0 - 5)(%r1),%r26\n"
"	addil	L'_GLOBAL_OFFSET_TABLE_ - ($PIC_pcrel$0 - 9),%r19\n"
"	ldw	R'_GLOBAL_OFFSET_TABLE_ - ($PIC_pcrel$0 - 13)(%r1),%r20\n"
"	sub	%r26,%r20,%r20\n"
	/* Look for DT_PLTGOT among the dynamic entries.  */
"	ldw,ma	8(%r26),%r19\n"
"1:	cmpib,=,n 3,%r19,2f\n"
"	cmpib,<>,n 0,%r19,1b\n"
"	ldw,ma	8(%r26),%r19\n"
	/* Not there.  */
"	iitlbp	%r0,(%sr0,%r0)\n"
"2:	ldw	-4(%r26),%r19\n"
"	add	%r19,%r20,%r19\n"
	/* Keep our gp: %r19 does not survive the call.  */
"	copy	%r19,%r4\n"
"	bl	_dl_start,%rp\n"
"	ldo	-4(%r24),%r26\n"
"	.size	_start, . - _start\n"
"\n"
"	.globl	_dl_start_user\n"
"	.type	_dl_start_user,@function\n"
"_dl_start_user:\n"
	/* Save the user entry point address in %r3.  */
"	copy	%ret0,%r3\n"
"	copy	%r4,%r19\n"
	/* See if we were run as a command with the executable file
	   name as an extra leading argument.  */
"	addil	LT'_dl_skip_args,%r19\n"
"	ldw	RT'_dl_skip_args(%r1),%r20\n"
"	ldw	0(%r20),%r20\n"
"	ldw	-40(%sp),%r25\n"
"	comib,=	0,%r20,3f\n"
"	ldw	-44(%sp),%r24\n"
"	sub	%r25,%r20,%r25\n"
"	sh2add	%r20,%r24,%r24\n"
"3:\n"
"	.pushsection .data\n"
"	.align	8\n"
"__dl_fini_plabel:\n"
"	.word	_dl_fini\n"
"	.word	0xdeadbeef\n"
"	.popsection\n"
"	addil	LT'__dl_fini_plabel,%r19\n"
"	ldw	RT'__dl_fini_plabel(%r1),%r23\n"
"	stw	%r19,4(%r23)\n"
"	depi	2,31,2,%r23\n"
	/* Enter the executable with its own gp, also as the dp of
	   non-PIC code, and with the stack as the kernel left it.  */
"	addil	LT'_dl_hppa_main_gp,%r19\n"
"	ldw	RT'_dl_hppa_main_gp(%r1),%r20\n"
"	ldw	0(%r20),%r19\n"
"	copy	%r19,%r27\n"
"	bv	%r0(%r3)\n"
"	ldo	-64(%sp),%sp\n"
"	.size	_dl_start_user, . - _dl_start_user\n"
"	.popsection\n"
);

/* Get a pointer to the argv array.  On many platforms this can be just
 * the address of the first argument, on other platforms we need to
 * do something a little more subtle here.  */
#define GET_ARGV(ARGVP, ARGS) ARGVP = (((unsigned long *) ARGS) + 1)

/* Calls to functions that are not hidden may go through the PLT, which
 * is not relocated yet.  */
#define NO_FUNCS_BEFORE_BOOTSTRAP

/* Record the gp of the executable for _dl_start_user.  */
#define START() do {							\
	_dl_hppa_main_gp = _dl_loaded_modules->dynamic_info[DT_PLTGOT];	\
	return _dl_elf_main;						\
} while (0)

/* ld.so is linked with -Bsymbolic, but hppa has no relative relocs:
 * local references come as R_PARISC_DIR32 against a section symbol or
 * no symbol, function pointers as R_PARISC_PLABEL32 and PLT slots as
 * R_PARISC_IPLT.  A plabel of a global function keeps its symbol even
 * so, and gets a descriptor from the boot table.  Avoid a switch
 * statement: its table could need relocating itself.  */
#define ARCH_NEEDS_BOOTSTRAP_RELOCS

static __always_inline
void PERFORM_BOOTSTRAP_RELOC(ELF_RELOC *rpnt, unsigned long *reloc_addr,
	unsigned long symbol_addr, ElfW(Addr) load_addr, ElfW(Sym) *sym)
{
	unsigned long r_type = ELF_R_TYPE(rpnt->r_info);
	ElfW(Addr) value;
	ElfW(Addr) gp;

	if (sym == NULL)
		symbol_addr = load_addr;
	else if (sym->st_shndx == SHN_UNDEF)
		symbol_addr = 0;
	value = symbol_addr + rpnt->r_addend;

	if (r_type == R_PARISC_DIR32) {
		/* .eh_frame can have unaligned words.  */
		hppa_store_unaligned(reloc_addr, value);
	} else if (r_type == R_PARISC_PLABEL32) {
		/* Without a global symbol it already points at a
		   descriptor in .plt, plus 2.  */
		if (sym != NULL && ELF_ST_BIND(sym->st_info) != STB_LOCAL
		    && symbol_addr != 0) {
			/* Nothing has been called yet: %r19 is still the
			   gp _start set up.  */
			__asm__("copy	%%r19,%0" : "=r" (gp));
			value = _dl_hppa_boot_make_fptr(value, gp);
		}
		*reloc_addr = value;
	} else if (r_type == R_PARISC_IPLT) {
		struct hppa_fdesc *fd = (struct hppa_fdesc *) reloc_addr;

		__asm__("copy	%%r19,%0" : "=r" (gp));
		fd->ip = value;
		fd->gp = gp;
	} else if (r_type != R_PARISC_NONE)
		_dl_exit(1);
}
