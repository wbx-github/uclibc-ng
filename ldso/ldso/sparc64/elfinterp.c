/* sparc64 ELF shared library loader suppport
 *
 * The PLT setup and fixup are ported from GNU libc.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include "ldso.h"

#if defined(USE_TLS) && USE_TLS
#include "dl-tls.h"
#endif

extern void _dl_linux_resolve_0(void) attribute_hidden;
extern void _dl_linux_resolve_1(void) attribute_hidden;

/* Make stores to instructions visible to the instruction fetch.  */
static __always_inline void
sparc64_flush(void *addr)
{
	__asm__ __volatile__("flush %0" : : "r" (addr) : "memory");
}

struct sparc64_unaligned_quad {
	Elf64_Addr val;
} __attribute__((packed, may_alias));

struct sparc64_unaligned_word {
	Elf32_Word val;
} __attribute__((packed, may_alias));

struct sparc64_unaligned_half {
	Elf32_Half val;
} __attribute__((packed, may_alias));

/* .PLT0 and .PLT1 load the 64-bit address of a trampoline and jump to
 * it, leaving their own address + 24 in %g4:
 *	sethi	%hh(resolve), %g4
 *	sethi	%lm(resolve), %g5
 *	or	%g4, %hm(resolve), %g4
 *	or	%g5, %lo(resolve), %g5
 *	sllx	%g4, 32, %g4
 *	add	%g4, %g5, %g5
 *	jmpl	%g5, %g4
 *	 nop
 */
static void
sparc64_build_plt_header(unsigned int *plt, Elf64_Addr resolve)
{
	plt[0] = 0x09000000 | (resolve >> (64 - 22));
	plt[1] = 0x0b000000 | ((resolve >> 10) & 0x003fffff);
	plt[2] = 0x88112000 | ((resolve >> 32) & 0x3ff);
	plt[3] = 0x8a116000 | (resolve & 0x3ff);
	plt[4] = 0x89293020;
	plt[5] = 0x8a010005;
	plt[6] = 0x89c14000;
	plt[7] = 0x01000000;
}

void
_dl_sparc64_init_plt(unsigned long *got_base, struct elf_resolve *tpnt)
{
	unsigned int *plt = (unsigned int *) got_base;
	int i;

	if (!plt || !tpnt->dynamic_info[DT_JMPREL])
		return;

	sparc64_build_plt_header(plt, (Elf64_Addr) _dl_linux_resolve_0);
	sparc64_build_plt_header(plt + 8, (Elf64_Addr) _dl_linux_resolve_1);
	/* The cookie for the trampolines goes at the start of .PLT2;
	 * .PLT3 is unused.  */
	*(struct elf_resolve **) (plt + 16) = tpnt;

	for (i = 0; i < 16; i += 2)
		sparc64_flush(plt + i);
}

/* Bind the PLT entry of R_SPARC_JMP_SLOT reloc RPNT, at RELOC_ADDR, to
 * VALUE, which includes the addend.
 *
 * Entries .PLT32768 and up jump through a pointer, relative to the call
 * in the entry; for those the addend is minus the link-time address of
 * that call, and RELOC_ADDR points at the pointer.
 *
 * The others are 8 instructions, the first two "sethi (. - .PLT0), %g1"
 * and "ba,a,pt %xcc, .PLT1", then nops.  Keep the sethi and rewrite from
 * the branch onwards, the branch itself last: until it changes, the
 * entry does not get to the other new instructions, so another thread
 * may go through it at any time.  */
static void
_dl_sparc64_fixup_plt(struct elf_resolve *tpnt, ELF_RELOC *rpnt,
		      Elf64_Addr *reloc_addr, Elf64_Addr value)
{
	unsigned int *insns;
	Elf64_Addr pc;
	Elf64_Sxword disp;

	if (rpnt->r_addend != 0) {
		*reloc_addr = value - DL_LOADADDR_BASE(tpnt->loadaddr);
		return;
	}

	insns = (unsigned int *) reloc_addr + 1;
	pc = (Elf64_Addr) insns;
	disp = value - pc;

	if (disp >= -0x800000 && disp < 0x800000) {
		/* ba,a value */
		insns[0] = 0x30800000 | ((disp >> 2) & 0x3fffff);
		sparc64_flush(insns);
	} else if ((value >> 32) == 0) {
		/* sethi %hi(value), %g1
		   jmpl %g1 + %lo(value), %g0  */
		insns[1] = 0x81c06000 | (value & 0x3ff);
		sparc64_flush(insns + 1);
		insns[0] = 0x03000000 | ((value >> 10) & 0x3fffff);
		sparc64_flush(insns);
	} else if ((disp = value - (pc + 4)) >= -0x80000000L
		   && disp < 0x80000000L) {
		/* mov %o7, %g1
		   call value
		    mov %g1, %o7  */
		insns[2] = 0x9e100001;
		sparc64_flush(insns + 2);
		insns[1] = 0x40000000 | ((disp >> 2) & 0x3fffffff);
		sparc64_flush(insns + 1);
		insns[0] = 0x8210000f;
		sparc64_flush(insns);
	} else {
		unsigned int high32 = value >> 32;
		unsigned int low32 = value;

		/* sethi %hh(value), %g1
		   sethi %lm(value), %g5
		   or %g1, %hm(value), %g1
		   or %g5, %lo(value), %g5
		   sllx %g1, 32, %g1
		   jmpl %g1 + %g5, %g0
		    nop  */
		insns[5] = 0x81c04005;
		sparc64_flush(insns + 5);
		insns[4] = 0x83287020;
		sparc64_flush(insns + 4);
		insns[3] = 0x8a116000 | (low32 & 0x3ff);
		sparc64_flush(insns + 3);
		insns[2] = 0x82106000 | (high32 & 0x3ff);
		sparc64_flush(insns + 2);
		insns[1] = 0x0b000000 | (low32 >> 10);
		sparc64_flush(insns + 1);
		insns[0] = 0x03000000 | (high32 >> 10);
		sparc64_flush(insns);
	}
}

unsigned long
_dl_linux_resolver(struct elf_resolve *tpnt, int reloc_entry)
{
	ELF_RELOC *this_reloc;
	char *strtab;
	ElfW(Sym) *symtab;
	int symtab_index;
	char *rel_addr;
	char *new_addr;
	Elf64_Addr *reloc_addr;
	char *symname;

	rel_addr = (char *)tpnt->dynamic_info[DT_JMPREL];
	this_reloc = (ELF_RELOC *)(rel_addr + reloc_entry);
	symtab_index = ELF_R_SYM(this_reloc->r_info);

	symtab = (ElfW(Sym) *)tpnt->dynamic_info[DT_SYMTAB];
	strtab = (char *)tpnt->dynamic_info[DT_STRTAB];
	symname = strtab + symtab[symtab_index].st_name;

	if (unlikely(SPARC64_R_TYPE(this_reloc->r_info) != R_SPARC_JMP_SLOT)) {
		_dl_dprintf(2, "%s: Incorrect relocation type in jump relocations\n",
			    _dl_progname);
		_dl_exit(1);
	}

	/* Address of the PLT entry, or its pointer, to fix up */
	reloc_addr = (Elf64_Addr *)(this_reloc->r_offset + tpnt->loadaddr);

	/* Get the address of the function */
	new_addr = _dl_find_hash(symname, &_dl_loaded_modules->symbol_scope, tpnt,
				 ELF_RTYPE_CLASS_PLT, NULL);
	if (unlikely(!new_addr)) {
		_dl_dprintf(2, "%s: can't resolve symbol '%s'\n", _dl_progname, symname);
		_dl_exit(1);
	}

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_bindings) {
		_dl_dprintf(_dl_debug_file, "\nresolve function: %s", symname);
		if (_dl_debug_detail)
			_dl_dprintf(_dl_debug_file, "\tpatched plt @ %x ==> %x",
				    reloc_addr, new_addr);
	}
	if (!_dl_debug_nofixups)
#endif
		_dl_sparc64_fixup_plt(tpnt, this_reloc, reloc_addr,
				      (Elf64_Addr) new_addr + this_reloc->r_addend);

	return (unsigned long)new_addr;
}

static int
_dl_parse(struct elf_resolve *tpnt, struct r_scope_elem *scope,
	  unsigned long rel_addr, unsigned long rel_size,
	  int (*reloc_fnc) (struct elf_resolve *tpnt, struct r_scope_elem *scope,
			    ELF_RELOC *rpnt, ElfW(Sym) *symtab, char *strtab))
{
	unsigned int i;
	char *strtab;
	ElfW(Sym) *symtab;
	ELF_RELOC *rpnt;
	int symtab_index;

	/* Parse the relocation information */
	rpnt = (ELF_RELOC *)rel_addr;
	rel_size = rel_size / sizeof(ELF_RELOC);

	symtab = (ElfW(Sym) *)tpnt->dynamic_info[DT_SYMTAB];
	strtab = (char *)tpnt->dynamic_info[DT_STRTAB];

	for (i = 0; i < rel_size; i++, rpnt++) {
		int res;

		symtab_index = ELF_R_SYM(rpnt->r_info);

		debug_sym(symtab, strtab, symtab_index);
		debug_reloc(symtab, strtab, rpnt);

		res = reloc_fnc(tpnt, scope, rpnt, symtab, strtab);

		if (res == 0)
			continue;

		_dl_dprintf(2, "\n%s: ", _dl_progname);

		if (symtab_index)
			_dl_dprintf(2, "symbol '%s': ",
				strtab + symtab[symtab_index].st_name);

		if (unlikely(res < 0)) {
			int reloc_type = SPARC64_R_TYPE(rpnt->r_info);
			_dl_dprintf(2, "can't handle reloc type %x\n", reloc_type);
			_dl_exit(-res);
		} else if (unlikely(res > 0)) {
			_dl_dprintf(2, "can't resolve symbol\n");
			return res;
		}
	}

	return 0;
}

static int
_dl_do_reloc(struct elf_resolve *tpnt, struct r_scope_elem *scope,
	     ELF_RELOC *rpnt, ElfW(Sym) *symtab, char *strtab)
{
	int reloc_type;
	int symtab_index;
	char *symname;
#if defined USE_TLS && USE_TLS
	struct elf_resolve *tls_tpnt = NULL;
#endif
	struct symbol_ref sym_ref;
	ElfW(Addr) *reloc_addr;
	unsigned int *insn;
	ElfW(Addr) symbol_addr;
	ElfW(Addr) value;
#if defined (__SUPPORT_LD_DEBUG__)
	ElfW(Addr) old_val;
#endif

	reloc_addr = (ElfW(Addr)*)(tpnt->loadaddr + (unsigned long)rpnt->r_offset);
	insn = (unsigned int *) reloc_addr;
	reloc_type = SPARC64_R_TYPE(rpnt->r_info);
	symtab_index = ELF_R_SYM(rpnt->r_info);
	sym_ref.sym = &symtab[symtab_index];
	sym_ref.tpnt = NULL;
	symbol_addr = 0;
	symname = strtab + sym_ref.sym->st_name;

	if (symtab_index) {
		symbol_addr = (ElfW(Addr))_dl_find_hash(symname, scope, tpnt,
				elf_machine_type_class(reloc_type), &sym_ref);

		/*
		 * We want to allow undefined references to weak symbols - this might
		 * have been intentional.  We should not be linking local symbols
		 * here, so all bases should be covered.
		 */
		if (unlikely(!symbol_addr &&
			(ELF_ST_TYPE(symtab[symtab_index].st_info) != STT_TLS || !sym_ref.tpnt) &&
			(ELF_ST_BIND(symtab[symtab_index].st_info) != STB_WEAK))) {
			return 1;
		}
		if (_dl_trace_prelink) {
			_dl_debug_lookup(symname, tpnt, &symtab[symtab_index],
					 &sym_ref, elf_machine_type_class(reloc_type));
		}
#if defined USE_TLS && USE_TLS
		tls_tpnt = sym_ref.tpnt;
#endif
	} else {
		/*
		 * Relocs against STN_UNDEF are usually treated as using a
		 * symbol value of zero, and using the module containing the
		 * reloc itself.
		 */
		symbol_addr = sym_ref.sym->st_value;
#if defined USE_TLS && USE_TLS
		tls_tpnt = tpnt;
#endif
	}

	value = symbol_addr + rpnt->r_addend;

#if defined (__SUPPORT_LD_DEBUG__)
	old_val = 0;
	if (reloc_type == R_SPARC_64 || reloc_type == R_SPARC_GLOB_DAT
	    || reloc_type == R_SPARC_RELATIVE)
		old_val = *reloc_addr;
#endif

	switch (reloc_type) {
		case R_SPARC_NONE:
			break;
		case R_SPARC_RELATIVE:
			*reloc_addr = tpnt->loadaddr + rpnt->r_addend;
			break;
		case R_SPARC_GLOB_DAT:
		case R_SPARC_64:
			*reloc_addr = value;
			break;
		case R_SPARC_JMP_SLOT:
			_dl_sparc64_fixup_plt(tpnt, rpnt, reloc_addr, value);
			break;
		case R_SPARC_COPY:
			if (symbol_addr) {
#if defined (__SUPPORT_LD_DEBUG__)
				if (_dl_debug_move)
					_dl_dprintf(_dl_debug_file,
						    "\n%s move %d bytes from %x to %x",
						    symname, sym_ref.sym->st_size,
						    symbol_addr, reloc_addr);
#endif
				_dl_memcpy((char *)reloc_addr,
					   (char *)symbol_addr,
					   sym_ref.sym->st_size);
			}
			break;
		/* Data, possibly unaligned, as in .eh_frame.  */
		case R_SPARC_UA64:
			((struct sparc64_unaligned_quad *) reloc_addr)->val = value;
			break;
		case R_SPARC_32:
		case R_SPARC_UA32:
			((struct sparc64_unaligned_word *) reloc_addr)->val = value;
			break;
		case R_SPARC_16:
		case R_SPARC_UA16:
			((struct sparc64_unaligned_half *) reloc_addr)->val = value;
			break;
		case R_SPARC_8:
			*(unsigned char *) reloc_addr = value;
			break;
		case R_SPARC_DISP64:
			((struct sparc64_unaligned_quad *) reloc_addr)->val =
				value - (Elf64_Addr) reloc_addr;
			break;
		case R_SPARC_DISP32:
			((struct sparc64_unaligned_word *) reloc_addr)->val =
				value - (Elf64_Addr) reloc_addr;
			break;
		case R_SPARC_DISP16:
			((struct sparc64_unaligned_half *) reloc_addr)->val =
				value - (Elf64_Addr) reloc_addr;
			break;
		case R_SPARC_DISP8:
			*(unsigned char *) reloc_addr = value - (Elf64_Addr) reloc_addr;
			break;
		/* Instructions, in text relocated at load time.  */
		case R_SPARC_WDISP30:
			*insn = (*insn & 0xc0000000)
				| (((value - (Elf64_Addr) reloc_addr) >> 2) & 0x3fffffff);
			sparc64_flush(insn);
			break;
		case R_SPARC_HI22:
		case R_SPARC_LM22:
			*insn = (*insn & 0xffc00000) | ((value >> 10) & 0x3fffff);
			sparc64_flush(insn);
			break;
		case R_SPARC_LO10:
			*insn = (*insn & ~0x3ff) | (value & 0x3ff);
			sparc64_flush(insn);
			break;
		case R_SPARC_OLO10:
			*insn = (*insn & ~0x1fff)
				| (((value & 0x3ff) + SPARC64_R_DATA(rpnt->r_info)) & 0x1fff);
			sparc64_flush(insn);
			break;
		case R_SPARC_HH22:
			*insn = (*insn & 0xffc00000) | (value >> 42);
			sparc64_flush(insn);
			break;
		case R_SPARC_HM10:
			*insn = (*insn & ~0x3ff) | ((value >> 32) & 0x3ff);
			sparc64_flush(insn);
			break;
		case R_SPARC_H44:
			*insn = (*insn & 0xffc00000) | ((value >> 22) & 0x3fffff);
			sparc64_flush(insn);
			break;
		case R_SPARC_M44:
			*insn = (*insn & ~0x3ff) | ((value >> 12) & 0x3ff);
			sparc64_flush(insn);
			break;
		case R_SPARC_L44:
			*insn = (*insn & ~0xfff) | (value & 0xfff);
			sparc64_flush(insn);
			break;
#if defined USE_TLS && USE_TLS
		case R_SPARC_TLS_DTPMOD64:
			*reloc_addr = tls_tpnt->l_tls_modid;
			break;
		case R_SPARC_TLS_DTPOFF64:
			*reloc_addr = value;
			break;
		case R_SPARC_TLS_TPOFF64:
			CHECK_STATIC_TLS((struct link_map *) tls_tpnt);
			/* The TLS block lies below the thread pointer.  A local
			   TLS symbol has no symbol table entry, so the offset
			   inside the module's block travels in the addend and
			   symbol_addr is zero.  */
			*reloc_addr = value - tls_tpnt->l_tls_offset;
			break;
#endif
		default:
			return -1; /*call _dl_exit(1) */
	}

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_reloc && _dl_debug_detail
	    && (reloc_type == R_SPARC_64 || reloc_type == R_SPARC_GLOB_DAT
		|| reloc_type == R_SPARC_RELATIVE))
		_dl_dprintf(_dl_debug_file, "\tpatched: %x ==> %x @ %x\n",
			    old_val, *reloc_addr, reloc_addr);
#endif

	return 0;
}

/* The PLT entries are pc-relative and branch to .PLT1 or .PLT0 until
 * they are bound: there is nothing to do for them at load time.  */
static int
_dl_do_lazy_reloc(struct elf_resolve *tpnt, struct r_scope_elem *scope,
		  ELF_RELOC *rpnt, ElfW(Sym) *symtab, char *strtab)
{
	(void)tpnt;
	(void)scope;
	(void)symtab;
	(void)strtab;

	switch (SPARC64_R_TYPE(rpnt->r_info)) {
		case R_SPARC_NONE:
		case R_SPARC_JMP_SLOT:
			break;
		default:
			return -1; /*call _dl_exit(1) */
	}

	return 0;
}

void _dl_parse_lazy_relocation_information(struct dyn_elf *rpnt,
	unsigned long rel_addr, unsigned long rel_size)
{
	(void)_dl_parse(rpnt->dyn, NULL, rel_addr, rel_size, _dl_do_lazy_reloc);
}

int _dl_parse_relocation_information(struct dyn_elf *rpnt,
	struct r_scope_elem *scope, unsigned long rel_addr, unsigned long rel_size)
{
	return _dl_parse(rpnt->dyn, scope, rel_addr, rel_size, _dl_do_reloc);
}
