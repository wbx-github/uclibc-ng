/* hppa ELF shared library loader suppport
 *
 * The PLT and function descriptor handling follows GNU libc.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include "ldso.h"

#if defined(USE_TLS) && USE_TLS
#include "dl-tls.h"
#endif

extern int _dl_linux_resolve(void);

/* The stub binutils appends to .plt when the PLT can be bound lazily:

	1: ldw	0(%r20),%r21
	   bv	%r0(%r21)
	   ldw	4(%r20),%r21
	   b,l	1b,%r20
	   depi	0,31,2,%r20
	   .word 0x00c0ffee	(fixup_func)
	   .word 0xdeadbeef	(fixup_ltp)

   .got follows right after it.  A lazy PLT slot points at the b,l with
   the offset of its reloc in place of the gp, so the stub enters the
   fixup function with %r19 = reloc offset, %r20 = &fixup_func and
   %r21 = fixup_ltp.  */
#define PLT_ENTRY_SIZE		8
#define SIZEOF_PLT_STUB		(7 * 4)
#define GOT_FROM_PLT_STUB	(4 * 4)
#define PLT_STUB_FIXUP_FUNC	0x00c0ffee
#define PLT_STUB_FIXUP_LTP	0xdeadbeef

/* The gp of the code running now.  %r19 is only sure to hold it on
   entry to a function, so read it before making any call.  */
static __always_inline ElfW(Addr)
hppa_gp(void)
{
	ElfW(Addr) gp;

	__asm__ __volatile__("copy	%%r19,%0" : "=r" (gp) : : "memory");
	return gp;
}

/* The entry point of a C function pointer: a plabel when the code is
   PIC, the entry point itself in a static program.  */
static __always_inline ElfW(Addr)
hppa_func_ip(ElfW(Addr) fp)
{
	if (fp & 2)
		return ((struct hppa_fdesc *) (fp & ~3))->ip;
	return fp;
}

/*
 * Function descriptors.
 *
 * A function has to have one plabel, wherever its address is taken, or
 * function pointers do not compare equal.  The descriptors the PLABEL32
 * relocs of global symbols and dlsym hand out live in a hash table
 * keyed by entry point and gp.  They are never freed: a dlclose()d
 * object loaded again at the same address gets its old ones back.
 */
struct hppa_fptr {
	struct hppa_fdesc fd;	/* what a plabel points to */
	struct hppa_fptr *next;
};

#define HPPA_FPTR_HASH		256
#define HPPA_FPTR_BUCKET(ip)	(((ip) >> 2) & (HPPA_FPTR_HASH - 1))

static struct hppa_fptr *_dl_hppa_fptr_hash[HPPA_FPTR_HASH]
	__asm__("_dl_hppa_fptr_hash") __attribute_used__;

static __always_inline ElfW(Addr)
__dl_hppa_fptr_find(struct hppa_fptr **hash, ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct hppa_fptr *p;

	for (p = hash[HPPA_FPTR_BUCKET(ip)]; p; p = p->next)
		if (p->fd.ip == ip && p->fd.gp == gp)
			return (ElfW(Addr)) &p->fd | 2;
	return 0;
}

static __always_inline ElfW(Addr)
__dl_hppa_fptr_insert(struct hppa_fptr **hash, struct hppa_fptr *p,
		      ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct hppa_fptr **head = &hash[HPPA_FPTR_BUCKET(ip)];

	p->fd.ip = ip;
	p->fd.gp = gp;
	p->next = *head;
	*head = p;
	return (ElfW(Addr)) &p->fd | 2;
}

#ifdef IS_IN_rtld
/* ld.so makes plabels of its own global functions while relocating
 * itself, before it can malloc or use its GOT.  Take those from a
 * static pool, found pc-relative.  */
#define HPPA_FPTR_BOOT		64

static struct hppa_fptr _dl_hppa_fptr_boot[HPPA_FPTR_BOOT]
	__asm__("_dl_hppa_fptr_boot") __attribute_used__;
static unsigned int _dl_hppa_fptr_boot_used
	__asm__("_dl_hppa_fptr_boot_used") __attribute_used__;

#define HPPA_PCREL_ADDR(var, sym)					\
	__asm__("bl	1f,%0\n"					\
		"	addil	L'" sym " - ($PIC_pcrel$0 - 1),%0\n"	\
		"1:	ldo	R'" sym " - ($PIC_pcrel$0 - 5)(%%r1),%0\n" \
		: "=r" (var) : : "r1")

static __always_inline ElfW(Addr)
_dl_hppa_boot_make_fptr(ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct hppa_fptr **hash;
	struct hppa_fptr *pool;
	unsigned int *used;
	ElfW(Addr) ret;

	HPPA_PCREL_ADDR(hash, "_dl_hppa_fptr_hash");
	HPPA_PCREL_ADDR(pool, "_dl_hppa_fptr_boot");
	HPPA_PCREL_ADDR(used, "_dl_hppa_fptr_boot_used");

	ret = __dl_hppa_fptr_find(hash, ip, gp);
	if (ret)
		return ret;
	if (*used == HPPA_FPTR_BOOT)
		_dl_exit(1);
	return __dl_hppa_fptr_insert(hash, &pool[(*used)++], ip, gp);
}
#endif

ElfW(Addr) _dl_hppa_make_fptr(ElfW(Addr) ip, ElfW(Addr) gp)
{
	struct hppa_fptr *p;
	ElfW(Addr) ret;

	if (!ip)
		return 0;
	ret = __dl_hppa_fptr_find(_dl_hppa_fptr_hash, ip, gp);
	if (ret)
		return ret;
	p = _dl_malloc(sizeof(*p));
	if (!p) {
		_dl_dprintf(2, "%s: out of memory for function descriptors\n",
			    _dl_progname);
		_dl_exit(1);
	}
	return __dl_hppa_fptr_insert(_dl_hppa_fptr_hash, p, ip, gp);
}

ElfW(Addr) _dl_hppa_loadaddr_gp(ElfW(Addr) loadaddr)
{
	struct elf_resolve *tpnt;

	for (tpnt = _dl_loaded_modules; tpnt; tpnt = tpnt->next)
		if (tpnt->loadaddr == loadaddr)
			return tpnt->dynamic_info[DT_PLTGOT];
	return 0;
}

/* Whether the LEN bytes at ADDR lie in a PT_LOAD segment of an object.  */
static int _dl_hppa_addr_mapped(ElfW(Addr) addr, ElfW(Addr) len)
{
	struct elf_resolve *tpnt;
	unsigned long i;

	for (tpnt = _dl_loaded_modules; tpnt; tpnt = tpnt->next) {
		ElfW(Phdr) *ppnt = tpnt->ppnt;

		if (!ppnt)
			continue;
		for (i = 0; i < tpnt->n_phent; i++, ppnt++) {
			ElfW(Addr) start;

			if (ppnt->p_type != PT_LOAD)
				continue;
			start = DL_RELOC_ADDR(tpnt->loadaddr, ppnt->p_vaddr);
			if (addr >= start && addr - start < ppnt->p_memsz
			    && len <= ppnt->p_memsz - (addr - start))
				return 1;
		}
	}
	return 0;
}

const void *_dl_hppa_lookup_address(const void *address)
{
	ElfW(Addr) addr = (ElfW(Addr)) address;
	struct hppa_fptr *p;
	ElfW(Addr) ip;
	unsigned int i;

	if ((addr & 3) != 2)
		return address;
	addr &= ~3;

	for (i = 0; i < HPPA_FPTR_HASH; i++)
		for (p = _dl_hppa_fptr_hash[i]; p; p = p->next)
			if ((ElfW(Addr)) &p->fd == addr)
				return (const void *) p->fd.ip;

	/* A descriptor in .plt, of a local function or one the
	   executable took the address of.  */
	if (_dl_hppa_addr_mapped(addr, sizeof(struct hppa_fdesc))) {
		ip = ((struct hppa_fdesc *) addr)->ip;
		if (_dl_hppa_addr_mapped(ip, 4))
			return (const void *) ip;
	}
	return address;
}

/* Bind a PLT slot.  Callers load the entry point and the gp with two
   loads, so update both at once where the slot is aligned for it, as
   glibc does.  */
static void
hppa_fixup_plt(struct hppa_fdesc *fd, ElfW(Addr) ip, ElfW(Addr) gp)
{
	if ((ElfW(Addr)) fd & 7) {
		fd->gp = gp;
		__asm__ __volatile__("sync" : : : "memory");
		fd->ip = ip;
	} else {
		union {
			ElfW(Word) v[2];
			double d;
		} u;

		u.v[0] = ip;
		u.v[1] = gp;
		*(volatile double *) fd = u.d;
	}
}

/* Find the .got after the lazy PLT stub, and point the stub at
 * _dl_linux_resolve.  The last PLT slot comes right before the stub,
 * but go through all the slots in case the relocs are not in order. */
void _dl_hppa_init_got(struct elf_resolve *tpnt)
{
	/* Before any call.  */
	ElfW(Addr) gp = hppa_gp();
	ELF_RELOC *jmprel = (ELF_RELOC *) tpnt->dynamic_info[DT_JMPREL];
	ELF_RELOC *rpnt;
	ElfW(Addr) *got = NULL;

	tpnt->dynamic_info[DT_HPPA_GOT_IDX] = 0;
	if (!jmprel)
		return;

	rpnt = jmprel + tpnt->dynamic_info[DT_PLTRELSZ] / sizeof(ELF_RELOC);
	while (rpnt-- > jmprel) {
		if (ELF_R_TYPE(rpnt->r_info) != R_PARISC_IPLT)
			continue;
		got = (ElfW(Addr) *) DL_RELOC_ADDR(tpnt->loadaddr,
			rpnt->r_offset + PLT_ENTRY_SIZE + SIZEOF_PLT_STUB);
		if (got[-2] == PLT_STUB_FIXUP_FUNC && got[-1] == PLT_STUB_FIXUP_LTP)
			break;
		got = NULL;
	}
	if (!got)
		return;

	got[-2] = hppa_func_ip((ElfW(Addr)) _dl_linux_resolve);
	got[-1] = gp;
	got[1] = (ElfW(Addr)) tpnt;
	tpnt->dynamic_info[DT_HPPA_GOT_IDX] = (unsigned long) got;
}

/* Called from _dl_linux_resolve with the offset of the R_PARISC_IPLT
 * reloc in .rela.plt.  Bind the slot and return it: _dl_linux_resolve
 * enters the function through it.  */
unsigned long _dl_linux_resolver(struct elf_resolve *tpnt, int reloc_entry)
{
	ELF_RELOC *this_reloc;
	char *strtab;
	ElfW(Sym) *symtab;
	int symtab_index;
	char *rel_addr;
	char *new_addr;
	struct hppa_fdesc *fd;
	struct symbol_ref sym_ref;
	ElfW(Addr) ip, gp;
	char *symname;

	rel_addr = (char *)tpnt->dynamic_info[DT_JMPREL];
	this_reloc = (ELF_RELOC *)(rel_addr + reloc_entry);
	symtab_index = ELF_R_SYM(this_reloc->r_info);

	symtab = (ElfW(Sym) *)tpnt->dynamic_info[DT_SYMTAB];
	strtab = (char *)tpnt->dynamic_info[DT_STRTAB];
	symname = strtab + symtab[symtab_index].st_name;

	if (unlikely(ELF_R_TYPE(this_reloc->r_info) != R_PARISC_IPLT)) {
		_dl_dprintf(2, "%s: Incorrect relocation type in jump relocations\n",
			    _dl_progname);
		_dl_exit(1);
	}

	/* Address of the PLT slot to fix up */
	fd = (struct hppa_fdesc *) DL_RELOC_ADDR(tpnt->loadaddr, this_reloc->r_offset);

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
		return _dl_hppa_make_fptr(ip, gp) & ~3;
	}
#endif
	hppa_fixup_plt(fd, ip, gp);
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

/* Text relocs, for code built without PIC: the left 21 and right 14
   bits of an address, in the immediates of an ldil/addil and an
   ldo/ldw.  As in glibc.  */
#define reassemble_21(as21)			\
	(  (((as21) & 0x100000) >> 20)		\
	 | (((as21) & 0x0ffe00) >> 8)		\
	 | (((as21) & 0x000180) << 7)		\
	 | (((as21) & 0x00007c) << 14)		\
	 | (((as21) & 0x000003) << 12))

#define reassemble_14(as14)			\
	(  (((as14) & 0x1fff) << 1)		\
	 | (((as14) & 0x2000) >> 13))

/* The instruction cache does not see stores: write the patched word
   back from the data cache and drop it from the instruction cache.  */
static __always_inline void
hppa_store_insn(ElfW(Addr) *insn_addr, ElfW(Addr) insn)
{
	*insn_addr = insn;
	__asm__ __volatile__("fdc	%%r0(%0)\n\t"
			     "sync\n\t"
			     "fic	%%r0(%%sr4,%0)\n\t"
			     "sync"
			     : : "r" (insn_addr) : "memory");
}

#define hppa_tls_reloc(type)			\
	((type) == R_PARISC_TLS_DTPMOD32	\
	 || (type) == R_PARISC_TLS_DTPOFF32	\
	 || (type) == R_PARISC_TLS_TPREL32)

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

	/* Local references come against a section symbol or no symbol.  */
	global = symtab_index
		 && ELF_ST_BIND(sym_ref.sym->st_info) != STB_LOCAL;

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
		 * value is an offset into its block: binutils puts it in
		 * the addend of a reloc without a symbol.
		 */
		symbol_addr = sym_ref.sym->st_value;
		if (!hppa_tls_reloc(reloc_type)
		    && ELF_ST_TYPE(sym_ref.sym->st_info) != STT_TLS)
			symbol_addr = DL_RELOC_ADDR(tpnt->loadaddr, symbol_addr);
		def_tpnt = tpnt;
	}

#if defined (__SUPPORT_LD_DEBUG__)
	old_val = 0;
	if (reloc_type != R_PARISC_NONE)
		old_val = hppa_load_unaligned(reloc_addr);
#endif

	switch (reloc_type) {
		case R_PARISC_NONE:
			break;
		case R_PARISC_DIR32:
			hppa_store_unaligned(reloc_addr, symbol_addr + rpnt->r_addend);
			break;
		case R_PARISC_DIR21L:
			hppa_store_insn(reloc_addr, (*reloc_addr & ~0x1fffff)
				| reassemble_21((symbol_addr
					+ ((rpnt->r_addend + 0x1000) & -0x2000)) >> 11));
			break;
		case R_PARISC_DIR14R:
			hppa_store_insn(reloc_addr, (*reloc_addr & ~0x3fff)
				| reassemble_14((symbol_addr & 0x7ff)
					+ (((rpnt->r_addend & 0x1fff) ^ 0x1000) - 0x1000)));
			break;
		case R_PARISC_PLABEL32:
			/* Without a global symbol the word already points
			   at a descriptor in .plt, plus 2.  */
			if (!global)
				*reloc_addr = symbol_addr + rpnt->r_addend;
			else if (!symbol_addr)
				*reloc_addr = 0;
			else
				*reloc_addr = _dl_hppa_make_fptr(
					symbol_addr + rpnt->r_addend,
					def_tpnt->dynamic_info[DT_PLTGOT]);
			break;
		case R_PARISC_IPLT:
			/* An undefined weak function is entered with the
			   gp of the caller.  */
			hppa_fixup_plt((struct hppa_fdesc *) reloc_addr,
				symbol_addr + rpnt->r_addend,
				(def_tpnt ? def_tpnt : tpnt)->dynamic_info[DT_PLTGOT]);
			break;
		case R_PARISC_COPY:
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
		case R_PARISC_TLS_DTPMOD32:
			*reloc_addr = def_tpnt->l_tls_modid;
			break;
		case R_PARISC_TLS_DTPOFF32:
			*reloc_addr = symbol_addr + rpnt->r_addend;
			break;
		case R_PARISC_TLS_TPREL32:
			CHECK_STATIC_TLS((struct link_map *) def_tpnt);
			*reloc_addr = symbol_addr + rpnt->r_addend
				      + def_tpnt->l_tls_offset;
			break;
#endif
		default:
			return -1; /*call _dl_exit(1) */
	}

#if defined (__SUPPORT_LD_DEBUG__)
	if (_dl_debug_reloc && _dl_debug_detail && reloc_type != R_PARISC_NONE)
		_dl_dprintf(_dl_debug_file, "\tpatched: %x ==> %x @ %x\n",
			    old_val, hppa_load_unaligned(reloc_addr), reloc_addr);
#endif

	return 0;
}

static int
_dl_do_lazy_reloc(struct elf_resolve *tpnt, struct r_scope_elem *scope,
		  ELF_RELOC *rpnt, ElfW(Sym) *symtab, char *strtab)
{
	int reloc_type;
	struct hppa_fdesc *fd;
	ElfW(Addr) got = tpnt->dynamic_info[DT_HPPA_GOT_IDX];
	ElfW(Addr) jmprel = tpnt->dynamic_info[DT_JMPREL];

	(void)scope;
	(void)symtab;
	(void)strtab;

	fd = (struct hppa_fdesc *) DL_RELOC_ADDR(tpnt->loadaddr, rpnt->r_offset);
	reloc_type = ELF_R_TYPE(rpnt->r_info);

	switch (reloc_type) {
		case R_PARISC_NONE:
			break;
		case R_PARISC_IPLT:
			if (ELF_R_SYM(rpnt->r_info)) {
				/* Enter the stub, with the reloc offset in
				   place of the gp.  */
				fd->ip = got - GOT_FROM_PLT_STUB;
				fd->gp = (ElfW(Addr)) rpnt - jmprel;
			} else {
				/* A local function: nothing to look up.  */
				fd->ip = DL_RELOC_ADDR(tpnt->loadaddr, rpnt->r_addend);
				fd->gp = tpnt->dynamic_info[DT_PLTGOT];
			}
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
	/* Without the stub there is no way into the resolver.  */
	if (rpnt->dyn->dynamic_info[DT_HPPA_GOT_IDX])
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
