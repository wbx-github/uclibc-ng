/* ia64 ELF shared library loader suppport
 *
 * The PLT and function descriptor handling follows GNU libc.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include "ldso.h"

#if defined(USE_TLS) && USE_TLS
#include "dl-tls.h"
#endif

extern int _dl_linux_resolve(void) attribute_hidden;

/*
 * Function descriptors.
 *
 * A function has to have one descriptor, wherever its address is
 * taken, or function pointers do not compare equal.  binutils puts the
 * descriptors of the local functions of an executable in its .opd; in
 * a shared object, and for the dynamic symbols of an executable, every
 * function pointer is an R_IA64_FPTR64LSB reloc, even against a local
 * symbol.  The descriptors those relocs and dlsym hand out live in a
 * hash table keyed by entry point and gp.  They are never freed: a
 * dlclose()d object loaded again at the same address gets its old ones
 * back.
 */
struct ia64_fptr {
	struct ia64_fdesc fd;	/* what a function pointer points to */
	struct ia64_fptr *next;
};

#define IA64_FPTR_HASH		256
#define IA64_FPTR_BUCKET(ip)	(((ip) >> 4) & (IA64_FPTR_HASH - 1))

static struct ia64_fptr *_dl_ia64_fptr_hash[IA64_FPTR_HASH]
	__asm__("_dl_ia64_fptr_hash") __attribute_used__;

static __always_inline ElfW(Addr)
__dl_ia64_fptr_find(struct ia64_fptr **hash, ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct ia64_fptr *p;

	for (p = hash[IA64_FPTR_BUCKET(ip)]; p; p = p->next)
		if (p->fd.ip == ip && p->fd.gp == gp)
			return (ElfW(Addr)) &p->fd;
	return 0;
}

static __always_inline ElfW(Addr)
__dl_ia64_fptr_insert(struct ia64_fptr **hash, struct ia64_fptr *p,
		      ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct ia64_fptr **head = &hash[IA64_FPTR_BUCKET(ip)];

	p->fd.ip = ip;
	p->fd.gp = gp;
	p->next = *head;
	*head = p;
	return (ElfW(Addr)) &p->fd;
}

#ifdef IS_IN_rtld
/* binutils does not put descriptors of its own in a shared object: a
 * function pointer to a function of ld.so, even a static one, is an
 * R_IA64_FPTR64LSB reloc against a local dynamic symbol.  ld.so makes
 * those descriptors while relocating itself, before it can malloc or
 * use its GOT, so take them from a static pool, found gp-relative.  */
#define IA64_FPTR_BOOT		64

static struct ia64_fptr _dl_ia64_fptr_boot[IA64_FPTR_BOOT]
	__asm__("_dl_ia64_fptr_boot") __attribute_used__;
static unsigned long _dl_ia64_fptr_boot_used
	__asm__("_dl_ia64_fptr_boot_used") __attribute_used__;

#define IA64_GPREL_ADDR(var, sym)					\
	__asm__("addl %0 = @gprel(" sym "#), gp" : "=r" (var))

static __always_inline ElfW(Addr)
_dl_ia64_boot_make_fptr(ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct ia64_fptr **hash;
	struct ia64_fptr *pool;
	unsigned long *used;
	ElfW(Addr) ret;

	IA64_GPREL_ADDR(hash, "_dl_ia64_fptr_hash");
	IA64_GPREL_ADDR(pool, "_dl_ia64_fptr_boot");
	IA64_GPREL_ADDR(used, "_dl_ia64_fptr_boot_used");

	ret = __dl_ia64_fptr_find(hash, ip, gp);
	if (ret)
		return ret;
	if (*used == IA64_FPTR_BOOT)
		_dl_exit(1);
	return __dl_ia64_fptr_insert(hash, &pool[(*used)++], ip, gp);
}
#endif

ElfW(Addr) _dl_ia64_make_fptr(ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct ia64_fptr *p;
	ElfW(Addr) ret;

	if (!ip)
		return 0;
	ret = __dl_ia64_fptr_find(_dl_ia64_fptr_hash, ip, gp);
	if (ret)
		return ret;
	p = _dl_malloc(sizeof(*p));
	if (!p) {
		_dl_dprintf(2, "%s: out of memory for function descriptors\n",
			    _dl_progname);
		_dl_exit(1);
	}
	return __dl_ia64_fptr_insert(_dl_ia64_fptr_hash, p, ip, gp);
}

ElfW(Addr) _dl_ia64_loadaddr_gp(ElfW(Addr) loadaddr)
{
	struct elf_resolve *tpnt;

	for (tpnt = _dl_loaded_modules; tpnt; tpnt = tpnt->next)
		if (tpnt->loadaddr == loadaddr)
			return tpnt->dynamic_info[DT_PLTGOT];
	return 0;
}

/* The object a PT_LOAD segment of which holds the LEN bytes at ADDR,
   with flags FLAGS among those of the segment.  */
static struct elf_resolve *
_dl_ia64_addr_object(ElfW(Addr) addr, ElfW(Addr) len, ElfW(Word) flags)
{
	struct elf_resolve *tpnt;
	unsigned long i;

	for (tpnt = _dl_loaded_modules; tpnt; tpnt = tpnt->next) {
		ElfW(Phdr) *ppnt = tpnt->ppnt;

		if (!ppnt)
			continue;
		for (i = 0; i < tpnt->n_phent; i++, ppnt++) {
			ElfW(Addr) start;

			if (ppnt->p_type != PT_LOAD
			    || (ppnt->p_flags & flags) != flags)
				continue;
			start = DL_RELOC_ADDR(tpnt->loadaddr, ppnt->p_vaddr);
			if (addr >= start && addr - start < ppnt->p_memsz
			    && len <= ppnt->p_memsz - (addr - start))
				return tpnt;
		}
	}
	return NULL;
}

const void *_dl_ia64_lookup_address(const void *address)
{
	ElfW(Addr) addr = (ElfW(Addr)) address;
	struct ia64_fdesc *fd;
	struct elf_resolve *tpnt;
	struct ia64_fptr *p;
	unsigned int i;

	if (addr & 7)
		return address;

	for (i = 0; i < IA64_FPTR_HASH; i++)
		for (p = _dl_ia64_fptr_hash[i]; p; p = p->next)
			if (&p->fd == (struct ia64_fdesc *) addr)
				return (const void *) p->fd.ip;

	/* A descriptor in the .opd of an object: it holds the gp of that
	   object and an entry point in its text.  */
	tpnt = _dl_ia64_addr_object(addr, sizeof(*fd), PF_R);
	if (tpnt) {
		fd = (struct ia64_fdesc *) addr;
		if (fd->gp == tpnt->dynamic_info[DT_PLTGOT]
		    && !(fd->ip & 15)
		    && _dl_ia64_addr_object(fd->ip, 16, PF_X) == tpnt)
			return (const void *) fd->ip;
	}
	return address;
}

/* Bind a PLT slot.  The PLT entry loads the entry point with ld8.acq
   and the gp after it, so store the gp first and the entry point with
   release semantics.  */
static __always_inline void
ia64_fixup_plt(struct ia64_fdesc *fd, ElfW(Addr) ip, ElfW(Addr) gp)
{
	fd->gp = gp;
	__asm__ __volatile__("st8.rel [%0] = %1"
			     : : "r" (&fd->ip), "r" (ip) : "memory");
}

/* Point the PLT reserve at _dl_linux_resolve: PLT0 loads the module,
 * the entry point of the trampoline and its gp from there.  */
void _dl_ia64_init_got(struct elf_resolve *tpnt)
{
	ElfW(Addr) *reserve;
	struct ia64_fdesc *resolve = (struct ia64_fdesc *) _dl_linux_resolve;

	if (!tpnt->dynamic_info[DT_IA_64_PLT_RESERVE_IDX])
		return;
	reserve = (ElfW(Addr) *) DL_RELOC_ADDR(tpnt->loadaddr,
			tpnt->dynamic_info[DT_IA_64_PLT_RESERVE_IDX]);
	reserve[0] = (ElfW(Addr)) tpnt;
	reserve[1] = resolve->ip;
	reserve[2] = resolve->gp;
}

/* Called from _dl_linux_resolve with the offset of the R_IA64_IPLTLSB
 * reloc in .rela.IA_64.pltoff.  Bind the slot and return it:
 * _dl_linux_resolve enters the function through it.  */
unsigned long _dl_linux_resolver(struct elf_resolve *tpnt, int reloc_entry)
{
	ELF_RELOC *this_reloc;
	char *strtab;
	ElfW(Sym) *symtab;
	int symtab_index;
	char *rel_addr;
	char *new_addr;
	struct ia64_fdesc *fd;
	struct symbol_ref sym_ref;
	ElfW(Addr) ip, gp;
	char *symname;

	rel_addr = (char *)tpnt->dynamic_info[DT_JMPREL];
	this_reloc = (ELF_RELOC *)(rel_addr + reloc_entry);
	symtab_index = ELF_R_SYM(this_reloc->r_info);

	symtab = (ElfW(Sym) *)tpnt->dynamic_info[DT_SYMTAB];
	strtab = (char *)tpnt->dynamic_info[DT_STRTAB];
	symname = strtab + symtab[symtab_index].st_name;

	if (unlikely(ELF_R_TYPE(this_reloc->r_info) != R_IA64_IPLTLSB)) {
		_dl_dprintf(2, "%s: Incorrect relocation type in jump relocations\n",
			    _dl_progname);
		_dl_exit(1);
	}

	/* Address of the PLT slot to fix up */
	fd = (struct ia64_fdesc *) DL_RELOC_ADDR(tpnt->loadaddr, this_reloc->r_offset);

	sym_ref.sym = &symtab[symtab_index];
	sym_ref.tpnt = NULL;
	new_addr = _dl_find_hash(symname, &_dl_loaded_modules->symbol_scope, tpnt,
				 ELF_RTYPE_CLASS_PLT, &sym_ref);
	if (unlikely(!new_addr)) {
		_dl_dprintf(2, "%s: can't resolve symbol '%s'\n", _dl_progname, symname);
		_dl_exit(1);
	}
	ip = (ElfW(Addr)) new_addr + this_reloc->r_addend;
	gp = sym_ref.tpnt->dynamic_info[DT_PLTGOT];

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_bindings) {
		_dl_dprintf(_dl_debug_file, "\nresolve function: %s", symname);
		if (_dl_debug_detail) _dl_dprintf(_dl_debug_file,
				"\tpatched %x ==> %x @ %x", fd->ip, ip, fd);
	}
	if (_dl_debug_nofixups) {
		/* Leave the slot alone, and enter through a descriptor of
		   our own.  */
		return _dl_ia64_make_fptr(ip, gp);
	}
#endif
	ia64_fixup_plt(fd, ip, gp);
	return (unsigned long) fd;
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

#define ia64_tls_reloc(type)			\
	((type) == R_IA64_DTPMOD64LSB		\
	 || (type) == R_IA64_DTPREL64LSB	\
	 || (type) == R_IA64_TPREL64LSB)

static int
_dl_do_reloc(struct elf_resolve *tpnt, struct r_scope_elem *scope,
	     ELF_RELOC *rpnt, ElfW(Sym) *symtab, char *strtab)
{
	int reloc_type;
	int symtab_index;
	char *symname;
	struct elf_resolve *def_tpnt;
	struct symbol_ref sym_ref;
	ElfW(Addr) *reloc_addr;
	ElfW(Addr) symbol_addr;
	ElfW(Addr) value;
	int global;
#if defined (__SUPPORT_LD_DEBUG__)
	ElfW(Addr) old_val;
#endif

	reloc_addr = (ElfW(Addr)*) DL_RELOC_ADDR(tpnt->loadaddr, rpnt->r_offset);
	reloc_type = ELF_R_TYPE(rpnt->r_info);
	symtab_index = ELF_R_SYM(rpnt->r_info);
	sym_ref.sym = &symtab[symtab_index];
	sym_ref.tpnt = NULL;
	symname = strtab + sym_ref.sym->st_name;

	if (reloc_type == R_IA64_NONE)
		return 0;

#if defined (__SUPPORT_LD_DEBUG__)
	old_val = *reloc_addr;
#endif

	/* Local references come against a section symbol or no symbol.  */
	global = symtab_index
		 && ELF_ST_BIND(sym_ref.sym->st_info) != STB_LOCAL;

	if (R_IA64_TYPE(reloc_type) == R_IA64_TYPE(R_IA64_REL64LSB)) {
		/* binutils keeps the link-time value in the addend, and
		   in the word.  */
		value = DL_RELOC_ADDR(tpnt->loadaddr, rpnt->r_addend);
		def_tpnt = tpnt;
		goto store;
	}

	if (global) {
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
		def_tpnt = sym_ref.tpnt;
	} else {
		/*
		 * Relocs against STN_UNDEF or a local symbol are bound to
		 * the module containing the reloc itself.  For TLS the
		 * value is an offset into its block.
		 */
		symbol_addr = sym_ref.sym->st_value;
		if (!ia64_tls_reloc(reloc_type)
		    && ELF_ST_TYPE(sym_ref.sym->st_info) != STT_TLS)
			symbol_addr = DL_RELOC_ADDR(tpnt->loadaddr, symbol_addr);
		def_tpnt = tpnt;
	}

	/* An undefined weak symbol: the word becomes zero, as in glibc.  */
	if (!def_tpnt) {
		value = 0;
		if (reloc_type == R_IA64_IPLTLSB) {
			((struct ia64_fdesc *) reloc_addr)->gp = 0;
			((struct ia64_fdesc *) reloc_addr)->ip = 0;
			goto done;
		}
		goto store;
	}

	value = symbol_addr + rpnt->r_addend;

	if (R_IA64_TYPE(reloc_type) == R_IA64_TYPE(R_IA64_DIR64LSB)) {
		/* No adjustment.  */
	} else if (reloc_type == R_IA64_IPLTLSB) {
		ia64_fixup_plt((struct ia64_fdesc *) reloc_addr, value,
			       def_tpnt->dynamic_info[DT_PLTGOT]);
		goto done;
	} else if (R_IA64_TYPE(reloc_type) == R_IA64_TYPE(R_IA64_FPTR64LSB)) {
		value = _dl_ia64_make_fptr(value, def_tpnt->dynamic_info[DT_PLTGOT]);
	} else if (R_IA64_TYPE(reloc_type) == R_IA64_TYPE(R_IA64_PCREL64LSB)) {
		value -= (ElfW(Addr)) reloc_addr & -16;
	} else if (reloc_type == R_IA64_COPY) {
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
		goto done;
#if defined USE_TLS && USE_TLS
	} else if (R_IA64_TYPE(reloc_type) == R_IA64_TYPE(R_IA64_DTPMOD64LSB)) {
		value = def_tpnt->l_tls_modid;
	} else if (R_IA64_TYPE(reloc_type) == R_IA64_TYPE(R_IA64_DTPREL64LSB)) {
		/* The offset in the TLS block of the module.  */
	} else if (R_IA64_TYPE(reloc_type) == R_IA64_TYPE(R_IA64_TPREL64LSB)) {
		CHECK_STATIC_TLS((struct link_map *) def_tpnt);
		value += def_tpnt->l_tls_offset;
#endif
	} else {
		return -1; /*call _dl_exit(1) */
	}

store:
	if (R_IA64_FORMAT(reloc_type) == R_IA64_FORMAT_64LSB)
		*reloc_addr = value;
	else if (R_IA64_FORMAT(reloc_type) == R_IA64_FORMAT_32LSB)
		*(ElfW(Word) *) reloc_addr = value;
	else
		return -1; /*call _dl_exit(1) */

done:
#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_reloc && _dl_debug_detail)
		_dl_dprintf(_dl_debug_file, "\tpatched: %x ==> %x @ %x\n",
			    old_val, *reloc_addr, reloc_addr);
#endif

	return 0;
}

static int
_dl_do_lazy_reloc(struct elf_resolve *tpnt, struct r_scope_elem *scope,
		  ELF_RELOC *rpnt, ElfW(Sym) *symtab, char *strtab)
{
	int reloc_type;
	struct ia64_fdesc *fd;

	(void)scope;
	(void)symtab;
	(void)strtab;

	fd = (struct ia64_fdesc *) DL_RELOC_ADDR(tpnt->loadaddr, rpnt->r_offset);
	reloc_type = ELF_R_TYPE(rpnt->r_info);

	switch (reloc_type) {
		case R_IA64_NONE:
			break;
		case R_IA64_IPLTLSB:
			/* The slot enters the lazy PLT entry of the symbol,
			   which goes to PLT0 with the index of the reloc,
			   and holds the gp of the module.  binutils puts in
			   the link-time values.  */
			fd->ip = DL_RELOC_ADDR(tpnt->loadaddr, fd->ip);
			fd->gp = DL_RELOC_ADDR(tpnt->loadaddr, fd->gp);
			break;
		default:
			return -1; /*call _dl_exit(1) */
	}

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_reloc && _dl_debug_detail)
		_dl_dprintf(_dl_debug_file, "\tpatched_lazy: %x/%x @ %x\n",
			    fd->ip, fd->gp, fd);
#endif

	return 0;
}

int _dl_parse_lazy_relocation_information(struct dyn_elf *rpnt,
	unsigned long rel_addr, unsigned long rel_size)
{
	/* Without the PLT reserve there is no way into the resolver.  */
	if (rpnt->dyn->dynamic_info[DT_IA_64_PLT_RESERVE_IDX])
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
