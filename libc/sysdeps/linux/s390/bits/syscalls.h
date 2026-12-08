/*
 * Copyright (C) 2026 by Waldemar Brodkorb <wbx@uclibc-ng.org>
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 * ported from GNU libc
 */

/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   This file is part of the GNU C Library.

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

#ifndef _BITS_SYSCALLS_H
#define _BITS_SYSCALLS_H
#ifndef _SYSCALL_H
# error "Never use <bits/syscalls.h> directly; include <sys/syscall.h> instead."
#endif

#ifndef __ASSEMBLER__
#include <errno.h>

/* For Linux we can use the system call table in the header file
	/usr/include/asm/unistd.h
   of the kernel.  But these symbols do not follow the SYS_* syntax
   so we have to redefine the `SYS_ify' macro here.  */
#undef SYS_ify
#define SYS_ify(syscall_name)	(__NR_##syscall_name)

/* Define a macro which expands into the inline wrapper code for a system
   call.  */
#undef INLINE_SYSCALL
#define INLINE_SYSCALL(name, nr, args...)				\
  ({ unsigned long _sys_result = INTERNAL_SYSCALL (name, , nr, args);	\
     if (__builtin_expect (INTERNAL_SYSCALL_ERROR_P (_sys_result, ), 0))\
       {								\
	 __set_errno (INTERNAL_SYSCALL_ERRNO (_sys_result, ));		\
	 _sys_result = (unsigned long) -1;				\
       }								\
     (long) _sys_result; })

#undef INTERNAL_SYSCALL_DECL
#define INTERNAL_SYSCALL_DECL(err) do { } while (0)

/* The system call number is passed in %r1 and the "svc 0" form is
   used, which works for all system call numbers.  Arguments are passed
   in %r2-%r7, the result is returned in %r2.  All other registers are
   preserved by the kernel.  */
#define INTERNAL_SYSCALL_RAW(name, err, nr, args...)			\
  ({ long _sys_result;							\
     {									\
	DECLARGS_##nr (args)						\
	register unsigned long _nr __asm__ ("1") = (unsigned long) (name); \
	register long _ret __asm__ ("2");				\
	__asm__ __volatile__ (						\
		"svc	0"						\
		: "=d" (_ret)						\
		: "d" (_nr) ASMFMT_##nr					\
		: "memory");						\
	_sys_result = _ret;						\
     }									\
     _sys_result; })

#undef INTERNAL_SYSCALL
#define INTERNAL_SYSCALL(name, err, nr, args...)			\
	INTERNAL_SYSCALL_RAW (SYS_ify (name), err, nr, args)

#undef INTERNAL_SYSCALL_NCS
#define INTERNAL_SYSCALL_NCS(number, err, nr, args...)			\
	INTERNAL_SYSCALL_RAW (number, err, nr, args)

#undef INTERNAL_SYSCALL_ERROR_P
#define INTERNAL_SYSCALL_ERROR_P(val, err) \
  ((unsigned long) (val) >= (unsigned long) -4095)

#undef INTERNAL_SYSCALL_ERRNO
#define INTERNAL_SYSCALL_ERRNO(val, err)	(-(val))

/* Evaluate all arguments first (they may contain function calls which
   would clobber the argument registers), then load the registers.  */
#define DECLARGS_0()
#define DECLARGS_1(arg1)						\
	unsigned long _arg1 = (unsigned long) (arg1);			\
	register unsigned long _gpr2 __asm__ ("2") = _arg1;
#define DECLARGS_2(arg1, arg2)						\
	unsigned long _arg2 = (unsigned long) (arg2);			\
	DECLARGS_1 (arg1)						\
	register unsigned long _gpr3 __asm__ ("3") = _arg2;
#define DECLARGS_3(arg1, arg2, arg3)					\
	unsigned long _arg3 = (unsigned long) (arg3);			\
	DECLARGS_2 (arg1, arg2)						\
	register unsigned long _gpr4 __asm__ ("4") = _arg3;
#define DECLARGS_4(arg1, arg2, arg3, arg4)				\
	unsigned long _arg4 = (unsigned long) (arg4);			\
	DECLARGS_3 (arg1, arg2, arg3)					\
	register unsigned long _gpr5 __asm__ ("5") = _arg4;
#define DECLARGS_5(arg1, arg2, arg3, arg4, arg5)			\
	unsigned long _arg5 = (unsigned long) (arg5);			\
	DECLARGS_4 (arg1, arg2, arg3, arg4)				\
	register unsigned long _gpr6 __asm__ ("6") = _arg5;
#define DECLARGS_6(arg1, arg2, arg3, arg4, arg5, arg6)			\
	unsigned long _arg6 = (unsigned long) (arg6);			\
	DECLARGS_5 (arg1, arg2, arg3, arg4, arg5)			\
	register unsigned long _gpr7 __asm__ ("7") = _arg6;

#define ASMFMT_0
#define ASMFMT_1 , "0" (_gpr2)
#define ASMFMT_2 , "0" (_gpr2), "d" (_gpr3)
#define ASMFMT_3 , "0" (_gpr2), "d" (_gpr3), "d" (_gpr4)
#define ASMFMT_4 , "0" (_gpr2), "d" (_gpr3), "d" (_gpr4), "d" (_gpr5)
#define ASMFMT_5 , "0" (_gpr2), "d" (_gpr3), "d" (_gpr4), "d" (_gpr5), \
		   "d" (_gpr6)
#define ASMFMT_6 , "0" (_gpr2), "d" (_gpr3), "d" (_gpr4), "d" (_gpr5), \
		   "d" (_gpr6), "d" (_gpr7)

#endif /* ! __ASSEMBLER__  */
#endif /* _BITS_SYSCALLS_H */
