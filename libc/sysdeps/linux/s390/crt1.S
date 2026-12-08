/* Startup code compliant to the ELF s390 (64-bit) ABI.
   Copyright (C) 2001-2016 Free Software Foundation, Inc.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   In addition to the permissions in the GNU Lesser General Public
   License, the Free Software Foundation gives you unlimited
   permission to link the compiled version of this file with other
   programs, and to distribute those programs without any restriction
   coming from the use of this file. (The GNU Lesser General Public
   License restrictions do apply in other respects; for example, they
   cover modification of the file, and distribution when not linked
   into another program.)

   Note that people who make modified versions of this file are not
   obligated to grant this special exception for their modified
   versions; it is their choice whether to do so. The GNU Lesser
   General Public License gives permission to release a modified
   version without this exception; this exception also makes it
   possible to release a modified version which carries forward this
   exception.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; if not, see
   <http://www.gnu.org/licenses/>.  */

/* This is the canonical entry point, usually the first thing in the text
   segment.  Most registers' values are unspecified, except for:

   %r14		Contains a function pointer to be registered with `atexit'.
		This is how the dynamic linker arranges to have DT_FINI
		functions called for shared libraries that have been loaded
		before this code runs.

   %r15		The stack contains the arguments and environment:
		0(%r15)			argc
		8(%r15)			argv[0]
		...
		(8*argc)(%r15)		NULL
		(8*(argc+1))(%r15)	envp[0]
		...
					NULL
*/

#include <features.h>

	.text
	.globl	_start
	.type	_start,@function
_start:
	.cfi_startproc
	/* Mark r14 as undefined in order to stop unwinding here!  */
	.cfi_undefined %r14

	/* Load argc and argv from stack.  */
	lg	%r3,0(%r15)		/* argc */
	la	%r4,8(%r15)		/* argv */

	/* Remember the original stack pointer as stack_end.  */
	lgr	%r0,%r15

	/* Align the stack to a double word boundary.  */
	lghi	%r1,-16
	ngr	%r15,%r1

	/* Setup a stack frame and a parameter area for the arguments
	   which do not fit into registers.  */
	aghi	%r15,-176
	xc	0(8,%r15),0(%r15)	/* clear back-chain */

	/* __uClibc_main (main, argc, argv, init, fini, rtld_fini, stack_end)
	   main, argc, argv, init and fini are passed in %r2-%r6,
	   rtld_fini and stack_end in the parameter area.  */
	stg	%r14,160(%r15)		/* rtld_fini */
	stg	%r0,168(%r15)		/* stack_end */

#ifdef __PIC__
	larl	%r12,_GLOBAL_OFFSET_TABLE_
	larl	%r1,main@GOTENT
	lg	%r2,0(%r1)
	larl	%r1,_init@GOTENT
	lg	%r5,0(%r1)
	larl	%r1,_fini@GOTENT
	lg	%r6,0(%r1)
	brasl	%r14,__uClibc_main@PLT
#else
	larl	%r2,main
	larl	%r5,_init
	larl	%r6,_fini
	brasl	%r14,__uClibc_main
#endif

	/* Crash if __uClibc_main returns.  */
	.word	0
	.cfi_endproc
	.size	_start,.-_start

	/* Define a symbol for the first piece of initialized data.  */
	.data
	.globl	__data_start
__data_start:
	.long	0
	.weak	data_start
	data_start = __data_start
