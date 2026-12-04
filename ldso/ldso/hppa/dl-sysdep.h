/*
 * Various assembly language/system dependent hacks that are required
 * so that we can minimize the amount of platform specific code.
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

/* Define this if the system uses RELOCA.  */
#define ELF_USES_RELOCA

#include <elf.h>
#include <link.h>

/* Here we define the magic numbers that this dynamic loader should accept */
#define MAGIC1 EM_PARISC
#undef  MAGIC2

/* Used for error messages */
#define ELF_TARGET "hppa"

/* One dynamic_info slot of our own: the .got that follows the lazy PLT
   stub binutils puts at the end of .plt, as INIT_GOT found it.  Zero
   when there is no stub, and the PLT has to be bound at load time.  */
#define ARCH_NUM 1
#define DT_HPPA_GOT_IDX		(DT_NUM + OS_NUM)
#define ARCH_DYNAMIC_INFO(dpnt, dynamic, debug_addr) do { } while (0)

/* DT_PLTGOT is the value of the gp (%r19) of the object, and need not
   be the start of .got, so INIT_GOT goes looking for the stub.  */
struct elf_resolve;
extern void _dl_hppa_init_got(struct elf_resolve *tpnt);
#define INIT_GOT(GOT_BASE, MODULE) _dl_hppa_init_got(MODULE)

unsigned long _dl_linux_resolver(struct elf_resolve *tpnt, int reloc_entry);

/* A PLT slot is a function descriptor, filled in by R_PARISC_IPLT.  */
#define ELF_MACHINE_JMP_SLOT R_PARISC_IPLT

/* ELF_RTYPE_CLASS_PLT iff TYPE describes relocation of a PLT entry or
   TLS variable, so undefined references should not be allowed to
   define the value.
   ELF_RTYPE_CLASS_COPY iff TYPE should not be allowed to resolve to one
   of the main executable's symbols, as for a COPY reloc.  */
#define elf_machine_type_class(type)                           \
  ((ELF_RTYPE_CLASS_PLT * ((type) == R_PARISC_IPLT             \
     || (type) == R_PARISC_EPLT                                \
     || (type) == R_PARISC_TLS_DTPMOD32                        \
     || (type) == R_PARISC_TLS_DTPOFF32                        \
     || (type) == R_PARISC_TLS_TPREL32))                       \
   | (ELF_RTYPE_CLASS_COPY * ((type) == R_PARISC_COPY)))

/* A function pointer on hppa is a plabel: the address of a function
   descriptor with bit 1 set, which tells $$dyncall to load the entry
   point and the gp of the callee from it.  Without bit 1, $$dyncall
   branches to the address with the gp of the caller.  */
struct hppa_fdesc {
	ElfW(Addr) ip;
	ElfW(Addr) gp;
};

/* The one descriptor for the function at IP with gp GP, as a plabel.  */
extern ElfW(Addr) _dl_hppa_make_fptr(ElfW(Addr) ip, ElfW(Addr) gp);
/* The gp of the object loaded at LOADADDR.  */
extern ElfW(Addr) _dl_hppa_loadaddr_gp(ElfW(Addr) loadaddr);
/* The entry point of a plabel, or ADDRESS when it is not one.  */
extern const void *_dl_hppa_lookup_address(const void *address);

/* dlsym and the loader's own lookups of malloc and friends want
   something they can call: hand out a plabel for a function.  */
#define DL_FIND_HASH_VALUE(TPNT, TYPE, SYM)				\
	(((TYPE) & ELF_RTYPE_CLASS_DLSYM)				\
	 && ELF_ST_TYPE((SYM)->st_info) == STT_FUNC			\
	 ? _dl_hppa_make_fptr(						\
		DL_RELOC_ADDR((TPNT)->loadaddr, (SYM)->st_value),	\
		(TPNT)->dynamic_info[DT_PLTGOT])			\
	 : DL_RELOC_ADDR((TPNT)->loadaddr, (SYM)->st_value))

/* DT_INIT and DT_FINI are entry points; the init/fini arrays already
   hold plabels.  Call an entry point through a descriptor carrying the
   gp of its object, or it runs with the gp of the loader.  The
   descriptor is only reached through an integer, so gcc takes the
   stores to it as dead unless it is volatile.  */
#define DL_CALL_FUNC_AT_ADDR(ADDR, LOADADDR, SIGNATURE, ...)		\
({									\
	volatile struct hppa_fdesc __dl_fd;				\
	ElfW(Addr) __dl_fp = (ElfW(Addr)) (ADDR);			\
	if (!(__dl_fp & 2)) {						\
		__dl_fd.ip = __dl_fp;					\
		__dl_fd.gp = _dl_hppa_loadaddr_gp((ElfW(Addr)) (LOADADDR)); \
		__dl_fp = (ElfW(Addr)) &__dl_fd | 2;			\
	}								\
	(*SIGNATURE (void *) __dl_fp)(__VA_ARGS__);			\
})

/* dladdr is handed plabels; look up the code they point to.  */
#define DL_LOOKUP_ADDRESS(ADDRESS) _dl_hppa_lookup_address(ADDRESS)

/* R_PARISC_DIR32 words need not be aligned (.eh_frame), and an
   unaligned stw traps.  */
struct __hppa_unaligned_word {
	ElfW(Addr) val;
} __attribute__((packed, may_alias));

static __always_inline void
hppa_store_unaligned(void *p, ElfW(Addr) val)
{
	if ((ElfW(Addr)) p & 3)
		((struct __hppa_unaligned_word *) p)->val = val;
	else
		*(ElfW(Addr) *) p = val;
}

static __always_inline ElfW(Addr)
hppa_load_unaligned(const void *p)
{
	if ((ElfW(Addr)) p & 3)
		return ((const struct __hppa_unaligned_word *) p)->val;
	return *(const ElfW(Addr) *) p;
}

/* Return the link-time address of _DYNAMIC.  binutils stores it in the
   first word of .got, and the gp-relative load works before the
   loader has relocated itself.  */
static __always_inline ElfW(Addr)
elf_machine_dynamic(void)
{
	ElfW(Addr) dynamic;

	__asm__("bl	1f,%0\n"
		"	addil	L'_GLOBAL_OFFSET_TABLE_ - ($PIC_pcrel$0 - 1),%0\n"
		"1:	ldw	R'_GLOBAL_OFFSET_TABLE_ - ($PIC_pcrel$0 - 5)(%%r1),%0\n"
		: "=r" (dynamic) : : "r1");

	return dynamic;
}

/* Return the run-time load address of the shared object.  */
static __always_inline ElfW(Addr)
elf_machine_load_address(void)
{
	ElfW(Addr) dynamic;

	__asm__("bl	1f,%0\n"
		"	addil	L'_DYNAMIC - ($PIC_pcrel$0 - 1),%0\n"
		"1:	ldo	R'_DYNAMIC - ($PIC_pcrel$0 - 5)(%%r1),%0\n"
		: "=r" (dynamic) : : "r1");

	return dynamic - elf_machine_dynamic();
}

/* hppa has no R_PARISC_RELATIVE, but binutils counts every reloc
   without a symbol in DT_RELACOUNT: R_PARISC_DIR32, also unaligned in
   .eh_frame, and R_PARISC_PLABEL32 of a local function, which points
   at its descriptor in .plt.  Either way the value is the load address
   plus the addend.  */
static __always_inline void
elf_machine_relative(ElfW(Addr) load_off, const ElfW(Addr) rel_addr,
		     ElfW(Word) relative_count)
{
	ElfW(Rela) *rpnt = (ElfW(Rela) *) rel_addr;

	--rpnt;
	do {
		void *const reloc_addr = (void *) (load_off + (++rpnt)->r_offset);

		if (ELF32_R_TYPE(rpnt->r_info) != R_PARISC_NONE)
			hppa_store_unaligned(reloc_addr, load_off + rpnt->r_addend);
	} while (--relative_count);
}
