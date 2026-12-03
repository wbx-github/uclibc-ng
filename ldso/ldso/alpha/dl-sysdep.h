/*
 * Various assembly language/system dependent hacks that are required
 * so that we can minimize the amount of platform specific code.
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

/* Define this if the system uses RELOCA.  */
#define ELF_USES_RELOCA

#include <elf.h>
#include <link.h>

/* Here we define the magic numbers that this dynamic loader should accept */
#define MAGIC1 EM_ALPHA
#undef  MAGIC2

/* Used for error messages */
#define ELF_TARGET "alpha"

/* DT_ALPHA_PLTRO marks the read-only ("secure") PLT, where DT_PLTGOT
   points at .got.plt and a PLT call goes through a .got.plt slot.
   Without it DT_PLTGOT points at the old writable PLT, whose entries
   are code that has to be patched.  */
#define ARCH_NUM 1
#define DT_ALPHA_PLTRO_IDX	(DT_NUM + OS_NUM)

#define ARCH_DYNAMIC_INFO(dpnt, dynamic, debug_addr)	\
do {							\
	if ((dpnt)->d_tag == DT_ALPHA_PLTRO)		\
		(dynamic)[DT_ALPHA_PLTRO_IDX] = 1;	\
} while (0)

/* Initialization sequence for the GOT.  The secure PLT header loads the
   resolver from .got.plt[0] into $27 and the module from .got.plt[1]
   into $28.  The old PLT is always bound at load time instead, and its
   DT_PLTGOT points at code, so leave it alone.  */
#define INIT_GOT(GOT_BASE, MODULE)					\
do {									\
	if ((MODULE)->dynamic_info[DT_ALPHA_PLTRO_IDX]) {		\
		(GOT_BASE)[0] = (unsigned long) _dl_linux_resolve;	\
		(GOT_BASE)[1] = (unsigned long) (MODULE);		\
	}								\
} while (0)

struct elf_resolve;
unsigned long _dl_linux_resolver(struct elf_resolve *tpnt, int reloc_entry);

#define ELF_MACHINE_JMP_SLOT R_ALPHA_JMP_SLOT

/* ELF_RTYPE_CLASS_PLT iff TYPE describes relocation of a PLT entry or
   TLS variable, so undefined references should not be allowed to
   define the value.
   ELF_RTYPE_CLASS_COPY iff TYPE should not be allowed to resolve to one
   of the main executable's symbols, as for a COPY reloc.  */
#define elf_machine_type_class(type)                            \
  ((ELF_RTYPE_CLASS_PLT * ((type) == ELF_MACHINE_JMP_SLOT       \
     || (type) == R_ALPHA_DTPMOD64                              \
     || (type) == R_ALPHA_DTPREL64                              \
     || (type) == R_ALPHA_TPREL64))                             \
   | (ELF_RTYPE_CLASS_COPY * ((type) == R_ALPHA_COPY)))

/* Relocated words need not be aligned (packed data, .eh_frame), and an
   unaligned ldq/stq traps to the kernel.  Go through ldq_u/stq_u
   instead.  */
struct __alpha_unaligned_quad {
	Elf64_Addr val;
} __attribute__((packed, may_alias));

static __always_inline Elf64_Addr
elf_machine_load_unaligned(const void *p)
{
	return ((const struct __alpha_unaligned_quad *) p)->val;
}

static __always_inline void
elf_machine_store_unaligned(void *p, Elf64_Addr val)
{
	((struct __alpha_unaligned_quad *) p)->val = val;
}

/* Return the run-time load address of the shared object.  The linker
   defines __ehdr_start at the start of the first segment, and as a
   hidden symbol gcc reaches it gp-relative, which already works before
   the loader has relocated itself.  */
static __always_inline Elf64_Addr
elf_machine_load_address(void)
{
	extern const Elf64_Ehdr __ehdr_start attribute_hidden;
	return (Elf64_Addr) &__ehdr_start;
}

/* Return the link-time address of _DYNAMIC.  */
static __always_inline Elf64_Addr
elf_machine_dynamic(void)
{
	extern Elf64_Dyn _DYNAMIC[] attribute_hidden;
	return (Elf64_Addr) _DYNAMIC - elf_machine_load_address();
}

/* binutils leaves the R_ALPHA_RELATIVE addend in place as well as in
   r_addend; use the one in place, as glibc does.  */
static __always_inline void
elf_machine_relative(Elf64_Addr load_off, const Elf64_Addr rel_addr,
		     Elf64_Word relative_count)
{
	Elf64_Rela *rpnt = (Elf64_Rela *) rel_addr;

	--rpnt;
	do {
		void *const reloc_addr = (void *) (load_off + (++rpnt)->r_offset);

		elf_machine_store_unaligned(reloc_addr,
			elf_machine_load_unaligned(reloc_addr) + load_off);
	} while (--relative_count);
}
