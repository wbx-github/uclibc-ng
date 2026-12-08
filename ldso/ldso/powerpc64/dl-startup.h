/*
 * Architecture specific code used by dl-startup.c
 * PowerPC64 (ELFv2) version
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#if !defined _CALL_ELF || _CALL_ELF != 2
# error "uClibc-ng only supports the PowerPC64 ELFv2 ABI"
#endif

/* The kernel enters here with r1 pointing to argc and r12 holding the
   address of _start.  _dl_start returns the entry point of the
   application, which is entered with r12 set to that address (ELFv2
   global entry convention), r1 pointing to argc and the address of
   _dl_fini in r3 and r7.  */
__asm__(
    "	.text\n"
    "	.globl	_start\n"
    "	.type	_start,@function\n"
    "	.hidden	_start\n"
    "	.p2align 4\n"
    "_start:\n"
    "	addis	2,12,.TOC.-_start@ha\n"
    "	addi	2,2,.TOC.-_start@l\n"
    "	.localentry _start,.-_start\n"
    "	mr	3,1\n"			/* Pass SP to _dl_start in r3 */
    "	li	4,0\n"
    "	stdu	4,-128(1)\n"		/* Initial frame, clear back chain */
    "	bl	_dl_start\n"		/* Perform relocation */
    "	nop\n"
    "	mr	31,3\n"			/* Application entry point */
    "	addi	1,1,128\n"		/* Restore SP, now pointing to argc */
    /* Pass the termination function _dl_fini in r3 and r7.  */
    "	addis	7,2,_dl_fini@got@ha\n"
    "	ld	7,_dl_fini@got@l(7)\n"
    "	mr	3,7\n"
    "	li	0,0\n"
    "	mtlr	0\n"
    "	mr	12,31\n"
    "	mtctr	12\n"
    "	bctr\n"			/* Jump to entry point */
    "	.size	_start,.-_start\n"
    "	.previous\n"
);

/*
 * Get a pointer to the argv array.  On many platforms this can be just
 * the address of the first argument, on other platforms we need to
 * do something a little more subtle here.
 */
#define GET_ARGV(ARGVP, ARGS) ARGVP = (((unsigned long*) ARGS)+1)

/* ld.so is linked with -Bsymbolic, but undefined weak references and the
   like can still leave a few symbolic relocations.  */
#define ARCH_NEEDS_BOOTSTRAP_RELOCS

/*
 * Here is a macro to perform a relocation.  This is only used when
 * bootstrapping the dynamic loader.  RELP is the relocation that we
 * are performing, REL is the pointer to the address we are relocating.
 * SYMBOL is the symbol involved in the relocation, and LOAD is the
 * load address.
 */
static __always_inline
void PERFORM_BOOTSTRAP_RELOC(ELF_RELOC *rpnt, ElfW(Addr) *reloc_addr,
	ElfW(Addr) symbol_addr, ElfW(Addr) load_addr, ElfW(Sym) *sym)
{
	(void) sym;
	switch (ELF_R_TYPE(rpnt->r_info)) {
		case R_PPC64_NONE:
			break;
		case R_PPC64_RELATIVE:
			*reloc_addr = load_addr + rpnt->r_addend;
			break;
		case R_PPC64_ADDR64:
		case R_PPC64_GLOB_DAT:
		case R_PPC64_JMP_SLOT:
			*reloc_addr = symbol_addr + rpnt->r_addend;
			break;
		default:
			_dl_exit(100 + ELF_R_TYPE(rpnt->r_info));
	}
}
