/* Copyright (C) 1997,1998,2000,2003,2004,2005,2006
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

/* Define the machine-dependent type `jmp_buf'.  PowerPC64 version.  */
#ifndef _BITS_SETJMP_H
#define _BITS_SETJMP_H	1

#if !defined _SETJMP_H && !defined _PTHREAD_H
# error "Never include <bits/setjmp.h> directly; use <setjmp.h> instead."
#endif

/* The jmp_buf is an array of 'long int' to make writing the assembler
   easier.  The layout follows the PPC64 ELF ABI (glibc compatible):
   r1, r2, lr, r14-r31, cr/vrsave, fp14-fp31, v20-v31.  The 16 byte
   alignment allows the vector registers to be saved with stvx.  */
typedef long int __jmp_buf[64] __attribute__ ((__aligned__ (16)));

#endif  /* bits/setjmp.h */
