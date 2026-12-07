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
#define MAGIC1 EM_IA_64
#undef  MAGIC2

/* Used for error messages */
#define ELF_TARGET "ia64"

/* One dynamic_info slot of our own: DT_IA_64_PLT_RESERVE, the three
   words PLT0 loads the module, the entry point and the gp of the lazy
   binding trampoline from.  Kept as the link-time address.  */
#define ARCH_NUM 1
#define DT_IA_64_PLT_RESERVE_IDX	(DT_NUM + OS_NUM)
#define ARCH_DYNAMIC_INFO(dpnt, dynamic, debug_addr)			\
do {									\
	if ((dpnt)->d_tag == DT_IA_64_PLT_RESERVE)			\
		(dynamic)[DT_IA_64_PLT_RESERVE_IDX] = (dpnt)->d_un.d_ptr; \
} while (0)

/* Fill in the PLT reserve, if there is one, for lazy binding.  */
struct elf_resolve;
extern void _dl_ia64_init_got(struct elf_resolve *tpnt);
#define INIT_GOT(GOT_BASE, MODULE) _dl_ia64_init_got(MODULE)

/* Returns the bound PLT slot, a function descriptor, which
   _dl_linux_resolve enters the function through.  */
unsigned long _dl_linux_resolver(struct elf_resolve *tpnt, int reloc_entry);

/* binutils counts .rela.IA_64.pltoff in DT_RELASZ, at the end, or not,
   depending on the version.  */
#define ELF_MACHINE_PLTREL_MAY_OVERLAP 1

/* A PLT slot is a function descriptor, filled in by R_IA64_IPLTLSB.  */
#define ELF_MACHINE_JMP_SLOT R_IA64_IPLTLSB

/* ELF_RTYPE_CLASS_PLT iff TYPE describes relocation of a PLT entry or
   TLS variable, so undefined references should not be allowed to
   define the value.
   ELF_RTYPE_CLASS_COPY iff TYPE should not be allowed to resolve to one
   of the main executable's symbols, as for a COPY reloc.  */
#define elf_machine_type_class(type)					\
  ((ELF_RTYPE_CLASS_PLT * ((type) == R_IA64_IPLTLSB			\
     || (type) == R_IA64_DTPMOD64LSB					\
     || (type) == R_IA64_DTPREL64LSB					\
     || (type) == R_IA64_TPREL64LSB))					\
   | (ELF_RTYPE_CLASS_COPY * ((type) == R_IA64_COPY)))

/* The relocation types come in groups of four that differ only in the
   size and byte order of the word they apply to.  */
#define R_IA64_TYPE(R)		((R) & -8)
#define R_IA64_FORMAT(R)	((R) & 7)
#define R_IA64_FORMAT_32MSB	4
#define R_IA64_FORMAT_32LSB	5
#define R_IA64_FORMAT_64MSB	6
#define R_IA64_FORMAT_64LSB	7

/* A function pointer on ia64 is the address of a function descriptor:
   the entry point and the gp of the object the function is in.  The
   gp of an object is its DT_PLTGOT.  */
struct ia64_fdesc {
	ElfW(Addr) ip;
	ElfW(Addr) gp;
};

/* The one descriptor for the function at IP with gp GP.  */
extern ElfW(Addr) _dl_ia64_make_fptr(ElfW(Addr) ip, ElfW(Addr) gp);
/* The gp of the object loaded at LOADADDR.  */
extern ElfW(Addr) _dl_ia64_loadaddr_gp(ElfW(Addr) loadaddr);
/* The entry point of a function descriptor, or ADDRESS when it is not
   one.  */
extern const void *_dl_ia64_lookup_address(const void *address);

/* dlsym and the loader's own lookups of malloc and friends want
   something they can call: hand out a descriptor for a function.  */
#define DL_FIND_HASH_VALUE(TPNT, TYPE, SYM)				\
	(((TYPE) & ELF_RTYPE_CLASS_DLSYM)				\
	 && ELF_ST_TYPE((SYM)->st_info) == STT_FUNC			\
	 ? _dl_ia64_make_fptr(						\
		DL_RELOC_ADDR((TPNT)->loadaddr, (SYM)->st_value),	\
		(TPNT)->dynamic_info[DT_PLTGOT])			\
	 : DL_RELOC_ADDR((TPNT)->loadaddr, (SYM)->st_value))

/* DT_INIT and DT_FINI are entry points; the init and fini arrays hold
   descriptors already, and dl-array.c calls those directly.  Call an
   entry point through a descriptor carrying the gp of its object, or
   it runs with the gp of the loader.  The descriptor is only reached
   through an integer, so gcc takes the stores to it as dead unless it
   is volatile.  */
#define DL_CALL_FUNC_AT_ADDR(ADDR, LOADADDR, SIGNATURE, ...)		\
({									\
	volatile struct ia64_fdesc __dl_fd;				\
	__dl_fd.ip = (ElfW(Addr)) (ADDR);				\
	__dl_fd.gp = _dl_ia64_loadaddr_gp((ElfW(Addr)) (LOADADDR));	\
	(*SIGNATURE (void *) &__dl_fd)(__VA_ARGS__);			\
})

/* dladdr is handed function pointers; look up the code they point to.  */
#define DL_LOOKUP_ADDRESS(ADDRESS) _dl_ia64_lookup_address(ADDRESS)

/* Return the link-time address of _DYNAMIC.  The gp-relative load of
   a link-time constant works before the loader has relocated itself.  */
static __always_inline ElfW(Addr)
elf_machine_dynamic(void)
{
	ElfW(Addr) *p;

	__asm__(".section .sdata\n"
		"	.align 8\n"
		"__dl_dynamic_ltv%=:\n"
		"	data8	@ltv(_DYNAMIC#)\n"
		".previous\n"
		"	addl	%0 = @gprel(__dl_dynamic_ltv%=#), gp ;;"
		: "=r" (p));

	return *p;
}

/* Return the run-time load address of the shared object.  */
static __always_inline ElfW(Addr)
elf_machine_load_address(void)
{
	ElfW(Addr) ip;
	int *p;

	__asm__("1:	mov %0 = ip\n"
		".section .sdata\n"
		"	.align 8\n"
		"2:	data4	@ltv(1b)\n"
		".previous\n"
		"	addl	%1 = @gprel(2b), gp ;;"
		: "=r" (ip), "=r" (p));

	return ip - (ElfW(Addr)) *p;
}

/* The R_IA64_REL64LSB relocs DT_RELACOUNT counts: binutils keeps the
   link-time value in the word as well as in the addend.  */
static __always_inline void
elf_machine_relative(ElfW(Addr) load_off, const ElfW(Addr) rel_addr,
		     ElfW(Word) relative_count)
{
	ElfW(Rela) *rpnt = (ElfW(Rela) *) rel_addr;

	--rpnt;
	do {
		ElfW(Addr) *const reloc_addr = (void *) (load_off + (++rpnt)->r_offset);

		*reloc_addr = load_off + rpnt->r_addend;
	} while (--relative_count);
}
