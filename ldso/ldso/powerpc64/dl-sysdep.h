/*
 * Various assembly language/system dependent hacks that are required
 * so that we can minimize the amount of platform specific code.
 * PowerPC64 (ELFv2) version.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

/* Define this if the system uses RELOCA.  */
#define ELF_USES_RELOCA

#include <elf.h>
#include <link.h>

/* We always bind PLT entries at load time (see elfinterp.c), so the PLT
   does not need to know about the dynamic linker.  */
#define INIT_GOT(GOT_BASE,MODULE) do { } while (0)

/* Here we define the magic numbers that this dynamic loader should accept */
#define MAGIC1 EM_PPC64
#undef  MAGIC2

/* Used for error messages */
#define ELF_TARGET "powerpc64"

struct elf_resolve;
unsigned long _dl_linux_resolver(struct elf_resolve * tpnt, int reloc_entry);

/* ELF_RTYPE_CLASS_PLT iff TYPE describes relocation of a PLT entry or
   TLS variable, so undefined references should not be allowed to
   define the value.
   ELF_RTYPE_CLASS_NOCOPY iff TYPE should not be allowed to resolve to one
   of the main executable's symbols, as for a COPY reloc.  */
#define elf_machine_type_class(type)					\
  ((((type) == R_PPC64_JMP_SLOT						\
     || (type) == R_PPC64_DTPMOD64					\
     || (type) == R_PPC64_DTPREL64					\
     || (type) == R_PPC64_TPREL64) * ELF_RTYPE_CLASS_PLT)		\
   | (((type) == R_PPC64_COPY) * ELF_RTYPE_CLASS_COPY))

/* Return the run-time load address of the shared object.  This is
   computed PC relative, so it neither needs the TOC pointer nor any
   relocation to be done.  */
static __always_inline ElfW(Addr) __attribute__ ((unused))
elf_machine_load_address (void)
{
	ElfW(Addr) addr;

	__asm__ ("	bcl	20,31,1f\n"
		 "1:	mflr	%0\n"
		 "	addis	%0,%0,__ehdr_start-1b@ha\n"
		 "	addi	%0,%0,__ehdr_start-1b@l\n"
		 : "=b" (addr) : : "lr");
	return addr;
}

/* Return the link-time address of _DYNAMIC.  */
static __always_inline ElfW(Addr) __attribute__ ((unused))
elf_machine_dynamic (void)
{
	ElfW(Addr) runtime_dynamic;

	__asm__ ("	bcl	20,31,1f\n"
		 "1:	mflr	%0\n"
		 "	addis	%0,%0,_DYNAMIC-1b@ha\n"
		 "	addi	%0,%0,_DYNAMIC-1b@l\n"
		 : "=b" (runtime_dynamic) : : "lr");
	return runtime_dynamic - elf_machine_load_address ();
}

static __always_inline void
elf_machine_relative(Elf64_Addr load_off, const Elf64_Addr rel_addr,
		     Elf64_Word relative_count)
{
	Elf64_Rela *rpnt = (Elf64_Rela *) rel_addr;

	--rpnt;
	do {
		Elf64_Addr *const reloc_addr = (Elf64_Addr *) (load_off + (++rpnt)->r_offset);

		*reloc_addr = load_off + rpnt->r_addend;
	} while (--relative_count);
}
