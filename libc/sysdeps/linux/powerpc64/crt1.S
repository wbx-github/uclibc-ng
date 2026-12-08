/*
 * Startup code for PowerPC64 (ELFv2)
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Library General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU Library General Public License
 * for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this program; see the file COPYING.LIB.  If not, see
 * <http://www.gnu.org/licenses/>.
 */

#include <features.h>

#if !defined _CALL_ELF || _CALL_ELF != 2
# error "uClibc-ng only supports the PowerPC64 ELFv2 ABI"
#endif

/* On entry the kernel has cleared all registers except:
     r1  - stack pointer, pointing to argc
     r12 - address of _start (ELFv2 global entry point convention)
   When started by the dynamic linker, r7 holds the address of _dl_fini.  */

	.text
	.globl	_start
	.type	_start,@function
	.type	_init,%function
	.type	_fini,%function
#ifndef __UCLIBC_CTOR_DTOR__
	.weak	_init
	.weak	_fini
#endif
	.type	main,%function
	.type	__uClibc_main,%function

	.p2align 4
_start:
	addis	2,12,.TOC.-_start@ha
	addi	2,2,.TOC.-_start@l
	.localentry _start,.-_start

	mr	9,1		/* Save the stack pointer for stack_end.  */
	clrrdi	1,1,4		/* Align the stack to 16 bytes.  */
	li	0,0
	stdu	1,-128(1)	/* Set up an initial stack frame ...  */
	mtlr	0		/* ... and clear the LR.  */
	std	0,0(1)		/* Terminate the back chain.  */

	mr	8,7		/* rtld_fini: _dl_fini from ld.so or NULL.  */
	ld	4,0(9)		/* argc */
	addi	5,9,8		/* argv */

	/* __uClibc_main (main, argc, argv, _init, _fini, rtld_fini, stack_end).
	   _init and _fini may be undefined weak symbols, so load all
	   addresses from the GOT.  */
	addis	3,2,main@got@ha
	ld	3,main@got@l(3)
	addis	6,2,_init@got@ha
	ld	6,_init@got@l(6)
	addis	7,2,_fini@got@ha
	ld	7,_fini@got@l(7)
	bl	__uClibc_main
	nop
	/* __uClibc_main never returns.  */
	trap

	.size	_start,.-_start

/* Define a symbol for the first piece of initialized data.  */
	.data
	.globl __data_start
__data_start:
	.long 0
	.weak data_start
	data_start = __data_start
