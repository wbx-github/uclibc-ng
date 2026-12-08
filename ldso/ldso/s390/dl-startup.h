/*
 * Architecture specific code used by dl-startup.c
 * s390 (64-bit, z/Architecture) version.
 *
 * Parts taken from glibc/sysdeps/s390/s390-64/dl-machine.h
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

/* The kernel enters _start with %r15 pointing to argc.  _dl_start gets
   a pointer to argc and returns the user entry point in %r2.  The user
   entry point is called with %r15 pointing to argc again and with our
   finalizer function in %r14.  */
__asm__ (
	"	.text\n"
	"	.globl	_start\n"
	"	.type	_start,@function\n"
	"	.hidden	_start\n"
	"_start:\n"
	"	lgr	%r2,%r15\n"
	"	# Alloc stack frame\n"
	"	aghi	%r15,-160\n"
	"	# Set the back chain to zero\n"
	"	xc	0(8,%r15),0(%r15)\n"
	"	# Call _dl_start with %r2 pointing to arg on stack\n"
	"	brasl	%r14,_dl_start\n"
	"	# Save the user entry point address in %r8.\n"
	"	lgr	%r8,%r2\n"
	"	# Free stack frame, %r15 points to argc again\n"
	"	aghi	%r15,160\n"
	"	# Pass our finalizer function to the user in %r14.\n"
	"	larl	%r14,_dl_fini\n"
	"	# Jump to the user's entry point (saved in %r8).\n"
	"	br	%r8\n"
	"	.size	_start,.-_start\n"
	"	.previous\n"
);

/* Get a pointer to the argv array.  On many platforms this can be just
 * the address of the first argument, on other platforms we need to
 * do something a little more subtle here.  */
#define GET_ARGV(ARGVP, ARGS) ARGVP = (((unsigned long*) ARGS)+1)

/* Handle relocation of the symbols in the dynamic loader. */
static __always_inline
void PERFORM_BOOTSTRAP_RELOC(ELF_RELOC *rpnt, ElfW(Addr) *reloc_addr,
	ElfW(Addr) symbol_addr, ElfW(Addr) load_addr, ElfW(Sym) *sym)
{
	switch (ELF_R_TYPE(rpnt->r_info)) {
		case R_390_NONE:
			break;
		case R_390_64:
		case R_390_GLOB_DAT:
		case R_390_JMP_SLOT:
			*reloc_addr = symbol_addr + rpnt->r_addend;
			break;
		case R_390_RELATIVE:
			*reloc_addr = load_addr + rpnt->r_addend;
			break;
		default:
			_dl_exit(1);
	}
}
