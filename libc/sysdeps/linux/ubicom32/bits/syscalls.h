/*
 * Syscall interface for Ubicom32 Linux.
 *
 * Copyright (C) 2008-2010 Ubicom, Inc.
 *
 * Licensed under the LGPL v2.1 or later, see the file COPYING.LIB in this tarball.
 */
#ifndef _BITS_SYSCALLS_H
#define _BITS_SYSCALLS_H
#ifndef _SYSCALL_H
# error "Never use <bits/syscalls.h> directly; include <sys/syscall.h> instead."
#endif

/* The kernel headers (inherited from m68k) define these as
   "not supported", which breaks the generic wrappers.  */
#undef __NR_iopl
#undef __NR_vm86

/* The Ubicom 2.6.36 and 3.4 kernels define these numbers, but do not implement
   them (no TIF_RESTORE_SIGMASK, so pselect6/ppoll/epoll_pwait are wired to
   sys_ni_syscall).  Use select/poll/epoll_wait instead, otherwise select()
   and poll() always fail with ENOSYS.  The Linux 6.18 port has them, detect it
   by the time64 variants.  */
#ifndef __NR_ppoll_time64
# undef __NR_pselect6
# undef __NR_ppoll
# undef __NR_epoll_pwait
#endif

#ifndef UBICOM32_ARCH_VERSION
# if defined __UBICOM32_V5__
#  define UBICOM32_ARCH_VERSION 5
# elif defined __UBICOM32_V4__
#  define UBICOM32_ARCH_VERSION 4
# else
#  define UBICOM32_ARCH_VERSION 3
# endif
#endif

#ifdef __ASSEMBLER__

/* v3/v4 enter the kernel through a fixed trap address, v5 has a real
   syscall instruction.  */
#if UBICOM32_ARCH_VERSION >= 5
.macro __syscall
	syscall	a5
.endm
#else
.macro __syscall
	moveai	a5, #%hi(0x3FFC0030)
	calli	a5, 0x30(a5)
.endm
#endif

#else /* !__ASSEMBLER__ */

#include <errno.h>

/* Ubicom32 Linux takes the syscall number in d8 and up to six
   arguments in d0..d5.  The result is returned in d0.  */

#define __UBI32_LOADARGS_0(name, dummy...)				\
	__d8 = (long int)(name)
#define __UBI32_LOADARGS_1(name, a1)					\
	__UBI32_LOADARGS_0(name);					\
	__d0 = (long int)(a1)
#define __UBI32_LOADARGS_2(name, a1, a2)				\
	__UBI32_LOADARGS_1(name, a1);					\
	__d1 = (long int)(a2)
#define __UBI32_LOADARGS_3(name, a1, a2, a3)				\
	__UBI32_LOADARGS_2(name, a1, a2);				\
	__d2 = (long int)(a3)
#define __UBI32_LOADARGS_4(name, a1, a2, a3, a4)			\
	__UBI32_LOADARGS_3(name, a1, a2, a3);				\
	__d3 = (long int)(a4)
#define __UBI32_LOADARGS_5(name, a1, a2, a3, a4, a5)			\
	__UBI32_LOADARGS_4(name, a1, a2, a3, a4);			\
	__d4 = (long int)(a5)
#define __UBI32_LOADARGS_6(name, a1, a2, a3, a4, a5, a6)		\
	__UBI32_LOADARGS_5(name, a1, a2, a3, a4, a5);			\
	__d5 = (long int)(a6)

#if UBICOM32_ARCH_VERSION >= 5
# define __UBI32_SYSCALL_INSN	"syscall a5\n\t"
#else
# define __UBI32_SYSCALL_INSN	"moveai a5, #%%hi(0x3FFC0030)\n\t"	\
				"calli a5, 0x30(a5)\n\t"
#endif

#define INTERNAL_SYSCALL_NCS(name, err, nr, args...)			\
(__extension__								\
	({								\
		register long int __d0 __asm__ ("d0");			\
		register long int __d1 __asm__ ("d1");			\
		register long int __d2 __asm__ ("d2");			\
		register long int __d3 __asm__ ("d3");			\
		register long int __d4 __asm__ ("d4");			\
		register long int __d5 __asm__ ("d5");			\
		register long int __d8 __asm__ ("d8");			\
		__UBI32_LOADARGS_##nr (name, ##args);			\
		__asm__ __volatile__ (					\
			__UBI32_SYSCALL_INSN				\
			: "+r" (__d0), "+r" (__d1), "+r" (__d2),	\
			  "+r" (__d3), "+r" (__d4), "+r" (__d5),	\
			  "+r" (__d8)					\
			:						\
			: "cc", "memory",				\
			  "acc0_lo", "acc0_hi", "acc1_lo", "acc1_hi",	\
			  "source3",					\
			  "a0", "a3", "a4", "a5",			\
			  "d6", "d7", "d9", "d14", "d15");		\
		__d0;							\
	})								\
)

#endif /* __ASSEMBLER__ */
#endif /* _BITS_SYSCALLS_H */
