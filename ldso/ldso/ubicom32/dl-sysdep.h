/* Copyright (C) 2003, 2004 Red Hat, Inc.
 * Contributed by Alexandre Oliva <aoliva@redhat.com>
 * Copyright (C) 2008-2010 Ubicom, Inc.
 * Based on ../bfin/dl-sysdep.h
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

/*
 * Various assembly language/system dependent hacks that are required
 * so that we can minimize the amount of platform specific code.
 */

/* Define this if the system uses RELOCA.  */
#undef ELF_USES_RELOCA

/* JMPREL relocs are inside the DT_RELA table.  */
#define ELF_MACHINE_PLTREL_OVERLAP

#define DL_NO_COPY_RELOCS

/* Here we define the magic numbers that this dynamic loader should accept */
#define MAGIC1 EM_UBICOM32
#undef  MAGIC2

/* Used for error messages */
#define ELF_TARGET "UBICOM32"

/* Need bootstrap relocations */
#define ARCH_NEEDS_BOOTSTRAP_RELOCS

extern int _dl_linux_resolve(void) __attribute__((__visibility__("hidden")));

#undef SEND_EARLY_STDERR
#define SEND_EARLY_STDERR(S)						\
do {									\
	static const char __attribute__((section(".text"))) __s[] = (S); \
	const char *__p, *__scratch;					\
	__asm__ (							\
	"	call a3, 1f;				\n\t"		\
	"1:	movei	%0, #%%got_lo(1b)		\n\t"		\
	"	move.4	%0, (%3, %0)			\n\t"		\
	"	sub.4	%1, a3, %0;			\n\t"		\
	"	add.4	%1, %1, %2;			\n\t"		\
		: "=&d" (__scratch), "=&d" (__p)			\
		: "d" (__s), "a" (dl_boot_got_pointer)			\
		: "a3", "cc"						\
	);								\
	SEND_STDERR (__p);						\
	{	int __t;						\
		for (__t = 0; __t < 0x100000; __t++) __asm__ __volatile__ (""); } \
} while (0)

/* We only support loading FDPIC independently-relocatable shared
   libraries.  */
#define DL_CHECK_LIB_TYPE(epnt, piclib, _dl_progname, libname) \
do \
{ \
  if (((epnt)->e_flags & EF_UBICOM32_FDPIC) && ! ((epnt)->e_flags & EF_UBICOM32_PIC)) \
    (piclib) = 2; \
  else \
    { \
      _dl_internal_error_number = LD_ERROR_NOTDYN; \
      _dl_dprintf(2, "%s: '%s' is not an FDPIC shared library" \
		  "\n", (_dl_progname), (libname)); \
      _dl_close(infile); \
      return NULL; \
    } \
\
} \
while (0)

#if defined(__UBICOM32_FDPIC__)
#include "../fdpic/dl-sysdep.h"

/* gcc 4.4 for ubicom32 loads the entry point and GOT of a function
   descriptor for an indirect call through gen_const_mem, i.e. it treats
   the descriptor as read-only.  The descriptor DL_CALL_FUNC_AT_ADDR
   builds on the stack is rewritten on every iteration of the init/fini
   array loops, so gcc hoists the loads out of the loop and calls stale
   stack contents.  Pass the pointer through an asm so the loads depend
   on its output; the "m" input and the memory clobber keep the stores
   in front of it.  */
#undef _dl_stabilize_funcdesc
#define _dl_stabilize_funcdesc(val) \
  ({ __typeof__(val) __dl_fdp = (val); \
     __asm__ __volatile__ ("" : "+r" (__dl_fdp) : "m" (*__dl_fdp) : "memory"); \
     __dl_fdp; })

static __always_inline Elf32_Addr
elf_machine_load_address (void)
{
	/* Not used for FDPIC, the load map describes the load address.  */
	return 0;
}

static __always_inline void
elf_machine_relative (DL_LOADADDR_TYPE load_off, const Elf32_Addr rel_addr,
		      Elf32_Word relative_count)
{
	return;
}
#endif
