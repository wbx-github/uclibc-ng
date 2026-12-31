/* alpha ELF shared library loader suppport
 *
 * The old PLT fixup is ported from GNU libc.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include "ldso.h"

#if defined(USE_TLS) && USE_TLS
#include "dl-tls.h"
#endif

extern int _dl_linux_resolve(void);

/* Only the secure PLT is bound lazily, through .got.plt.  The old PLT
 * is code: bind it at load time by rewriting the entry to jump to the
 * function, as glibc does.  Its entries are 12 bytes and start 32 bytes
 * into the PLT, in the order of .rela.plt.  */
static void
_dl_alpha_fixup_old_plt(struct elf_resolve *tpnt, ELF_RELOC *rpnt,
			Elf64_Addr *got_addr, Elf64_Addr value)
{
	ELF_RELOC *rela_plt = (ELF_RELOC *) tpnt->dynamic_info[DT_JMPREL];
	Elf64_Word *plte = (Elf64_Word *) (tpnt->dynamic_info[DT_PLTGOT] + 32);
	long int edisp;
	int hi, lo;

	plte += 3 * (rpnt - rela_plt);

	/* Find the displacement from the plt entry to the function.  */
	edisp = (long int) (value - (Elf64_Addr) &plte[3]) / 4;

	if (edisp >= -0x100000 && edisp < 0x100000) {
		/* In range of a br: no load, and perfect branch prediction.  */
		hi = value - (Elf64_Addr) &plte[0];
		lo = (short int) hi;
		hi = (hi - lo) >> 16;

		/* lda $27,lo($27) */
		plte[1] = 0x237b0000 | (lo & 0xffff);
		/* br $31,function */
		plte[2] = 0xc3e00000 | (edisp & 0x1fffff);
	} else {
		hi = (Elf64_Addr) got_addr - (Elf64_Addr) &plte[0];
		lo = (short int) hi;
		hi = (hi - lo) >> 16;

		/* ldq $27,lo($27) */
		plte[1] = 0xa77b0000 | (lo & 0xffff);
		/* jmp $31,($27) */
		plte[2] = 0x6bfb0000;
	}

	/* The first instruction may only change once the others are in
	 * memory.  */
	__asm__ __volatile__("wmb" : : : "memory");

	/* ldah $27,hi($27) */
	plte[0] = 0x277b0000 | (hi & 0xffff);

	/* Make the new instructions visible to the instruction stream.  */
	__asm__ __volatile__("call_pal 0x86" : : : "memory");	/* imb */
}

unsigned long _dl_linux_resolver(struct elf_resolve *tpnt, int reloc_entry)
{
	ELF_RELOC *this_reloc;
	char *strtab;
	ElfW(Sym) *symtab;
	int symtab_index;
	char *rel_addr;
	char *new_addr;
	char **got_addr;
	char *symname;

	rel_addr = (char *)tpnt->dynamic_info[DT_JMPREL];
	this_reloc = (ELF_RELOC *)(rel_addr + reloc_entry);
	symtab_index = ELF_R_SYM(this_reloc->r_info);

	symtab = (ElfW(Sym) *)tpnt->dynamic_info[DT_SYMTAB];
	strtab = (char *)tpnt->dynamic_info[DT_STRTAB];
	symname = strtab + symtab[symtab_index].st_name;

	if (unlikely(ELF_R_TYPE(this_reloc->r_info) != R_ALPHA_JMP_SLOT)) {
		_dl_dprintf(2, "%s: Incorrect relocation type in jump relocations\n",
			    _dl_progname);
		_dl_exit(1);
	}

	/* Address of the .got.plt slot to fix up */
	got_addr = (char **)(this_reloc->r_offset + tpnt->loadaddr);

	/* Get the address of the GOT entry */
	new_addr = _dl_find_hash(symname, &_dl_loaded_modules->symbol_scope, tpnt,
				 ELF_RTYPE_CLASS_PLT, NULL);
	if (unlikely(!new_addr)) {
		_dl_dprintf(2, "%s: can't resolve symbol '%s'\n", _dl_progname, symname);
		_dl_exit(1);
	}
	new_addr += this_reloc->r_addend;

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_bindings) {
		_dl_dprintf(_dl_debug_file, "\nresolve function: %s", symname);
		if (_dl_debug_detail) _dl_dprintf(_dl_debug_file,
				"\tpatched %x ==> %x @ %x", *got_addr, new_addr, got_addr);
	}
	if (!_dl_debug_nofixups) {
		*got_addr = new_addr;
	}
#else
	*got_addr = new_addr;
#endif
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
			int reloc_type = ELF_R_TYPE(rpnt->r_info);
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
	ElfW(Addr) symbol_addr;
#if defined (__SUPPORT_LD_DEBUG__)
	ElfW(Addr) old_val;
#endif

	reloc_addr = (ElfW(Addr)*)(tpnt->loadaddr + (unsigned long)rpnt->r_offset);
	reloc_type = ELF_R_TYPE(rpnt->r_info);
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

#if defined (__SUPPORT_LD_DEBUG__)
	old_val = 0;
	if (reloc_type != R_ALPHA_NONE)
		old_val = elf_machine_load_unaligned(reloc_addr);
#endif

	switch (reloc_type) {
		case R_ALPHA_NONE:
			break;
		case R_ALPHA_GLOB_DAT:
			*reloc_addr = symbol_addr + rpnt->r_addend;
			break;
		case R_ALPHA_JMP_SLOT:
			*reloc_addr = symbol_addr + rpnt->r_addend;
			if (!tpnt->dynamic_info[DT_ALPHA_PLTRO_IDX])
				_dl_alpha_fixup_old_plt(tpnt, rpnt, reloc_addr,
							symbol_addr + rpnt->r_addend);
			break;
		case R_ALPHA_REFQUAD:
			elf_machine_store_unaligned(reloc_addr,
				symbol_addr + rpnt->r_addend);
			break;
		case R_ALPHA_RELATIVE:
			elf_machine_store_unaligned(reloc_addr,
				elf_machine_load_unaligned(reloc_addr) + tpnt->loadaddr);
			break;
		case R_ALPHA_COPY:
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
#if defined USE_TLS && USE_TLS
		case R_ALPHA_DTPMOD64:
			*reloc_addr = tls_tpnt->l_tls_modid;
			break;
		case R_ALPHA_DTPREL64:
			*reloc_addr = symbol_addr + rpnt->r_addend;
			break;
		case R_ALPHA_TPREL64:
			CHECK_STATIC_TLS((struct link_map *) tls_tpnt);
			/* A local TLS symbol has no symbol table entry, so the
			   offset inside the module's block travels in the
			   addend and symbol_addr is zero.  */
			*reloc_addr = symbol_addr + rpnt->r_addend
				      + tls_tpnt->l_tls_offset;
			break;
#endif
		default:
			return -1; /*call _dl_exit(1) */
	}

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_reloc && _dl_debug_detail && reloc_type != R_ALPHA_NONE)
		_dl_dprintf(_dl_debug_file, "\tpatched: %x ==> %x @ %x\n",
			    old_val, elf_machine_load_unaligned(reloc_addr),
			    reloc_addr);
#endif

	return 0;
}

static int
_dl_do_lazy_reloc(struct elf_resolve *tpnt, struct r_scope_elem *scope,
		  ELF_RELOC *rpnt, ElfW(Sym) *symtab, char *strtab)
{
	int reloc_type;
	ElfW(Addr) *reloc_addr;
#if defined (__SUPPORT_LD_DEBUG__)
	ElfW(Addr) old_val;
#endif

	(void)scope;
	(void)symtab;
	(void)strtab;

	reloc_addr = (ElfW(Addr)*)(tpnt->loadaddr + rpnt->r_offset);
	reloc_type = ELF_R_TYPE(rpnt->r_info);

#if defined (__SUPPORT_LD_DEBUG__)
	old_val = *reloc_addr;
#endif

	switch (reloc_type) {
		case R_ALPHA_NONE:
			break;
		case R_ALPHA_JMP_SLOT:
			/* The slot holds the link-time address of its PLT
			   entry, which branches to the PLT header.  */
			*reloc_addr += tpnt->loadaddr;
			break;
		default:
			return -1; /*call _dl_exit(1) */
	}

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_reloc && _dl_debug_detail)
		_dl_dprintf(_dl_debug_file, "\tpatched_lazy: %x ==> %x @ %x\n",
			    old_val, *reloc_addr, reloc_addr);
#endif

	return 0;
}

int _dl_parse_lazy_relocation_information(struct dyn_elf *rpnt,
	unsigned long rel_addr, unsigned long rel_size)
{
	if (rpnt->dyn->dynamic_info[DT_ALPHA_PLTRO_IDX])
		return _dl_parse(rpnt->dyn, NULL, rel_addr, rel_size, _dl_do_lazy_reloc);
	else
		_dl_parse_relocation_information(rpnt,
			&_dl_loaded_modules->symbol_scope, rel_addr, rel_size);
	return 0;
}

int _dl_parse_relocation_information(struct dyn_elf *rpnt,
	struct r_scope_elem *scope, unsigned long rel_addr, unsigned long rel_size)
{
	return _dl_parse(rpnt->dyn, scope, rel_addr, rel_size, _dl_do_reloc);
}
