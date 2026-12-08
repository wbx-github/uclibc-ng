/* Copyright (C) 1998, 1999, 2002, 2004, 2005, 2006, 2008
   Free Software Foundation, Inc.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; if not, see
   <http://www.gnu.org/licenses/>.  */

/* powerpc64 version, layout follows arch/powerpc/include/uapi/asm/ucontext.h
   and asm/sigcontext.h for __powerpc64__.  */

#ifndef _SYS_UCONTEXT_H
#define _SYS_UCONTEXT_H	1

#include <features.h>
#include <signal.h>
#include <endian.h>

struct pt_regs;

/* Number of general registers.  */
#define NGREG	48	/* includes r0-r31, nip, msr, lr, etc.   */
#define NFPREG	33	/* includes fp0-fp31 &fpscr.  */
#define NVRREG	34	/* includes v0-v31, vscr, & vrsave in split vectors */

typedef unsigned long gregset_t[NGREG];
typedef double fpregset_t[NFPREG];

/* Container for Altivec/VMX Vector Status and Control Register.  Only 32-bits
   but can only be copied to/from a 128-bit vector register.  So we allocated
   a whole quadword speedup save/restore.  */
typedef struct _libc_vscr
{
#if __BYTE_ORDER == __BIG_ENDIAN
	unsigned int __pad[3];
	unsigned int vscr_word;
#else
	unsigned int vscr_word;
	unsigned int __pad[3];
#endif
} vscr_t;

/* Container for Altivec/VMX registers and status.
   Must to be aligned on a 16-byte boundary. */
typedef struct _libc_vrstate
{
	unsigned int	vrregs[32][4];
	vscr_t		vscr;
	unsigned int	vrsave;
	unsigned int	__pad[3];
} vrregset_t  __attribute__((__aligned__(16)));

/* A machine context is exactly a struct sigcontext.  The v_regs field
   points into vmx_reserve (quadword aligned) or is NULL if the CPU has no
   VMX; it may only be used if AT_HWCAP has PPC_FEATURE_HAS_ALTIVEC.  */
typedef struct {
	unsigned long	__unused[4];
	int		signal;
	int		__pad0;
	unsigned long	handler;
	unsigned long	oldmask;
	struct pt_regs	*regs;
	gregset_t	gp_regs;
	fpregset_t	fp_regs;
	vrregset_t	*v_regs;
	/* 34 VMX quadwords + alignment slot + 32 VSX doublewords.  */
	long		vmx_reserve[NVRREG + NVRREG + 1 + 32];
} mcontext_t;

/* Userlevel context.  */
typedef struct ucontext
  {
    unsigned long int uc_flags;
    struct ucontext *uc_link;
    stack_t uc_stack;
    sigset_t uc_sigmask;
    /* The kernel reserves room for a 1024-bit signal mask.  */
    unsigned long int __uc_sigmask_pad[(128 - sizeof (sigset_t))
				       / sizeof (unsigned long int)];
    mcontext_t uc_mcontext;  /* last for extensibility */
  } ucontext_t;

#endif /* sys/ucontext.h */
