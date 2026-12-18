/* Machine-dependent pthreads configuration and inline functions.
   Ubicom32 version.
   Copyright (C) 2009 Ubicom, Inc.
   Copyright (C) 1996-2004 Free Software Foundation, Inc.
   This file is part of the GNU C Library.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public License as
   published by the Free Software Foundation; either version 2.1 of the
   License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; see the file COPYING.LIB.  If
   not, see <http://www.gnu.org/licenses/>.  */

#ifndef _PT_MACHINE_H
#define _PT_MACHINE_H   1

#include <features.h>

#ifndef PT_EI
# define PT_EI __extern_always_inline
#endif

/* Spinlock implementation; required.

   bset atomically sets a single bit in memory and reports in the
   condition codes whether it was set before, so we use bit 0 of the
   lock word.  Returns 0 if the lock was free (and is now taken), 1 if
   it was already taken.  */
PT_EI long int
testandset (int *spinlock)
{
	long int ret;

	__asm__ __volatile__ (
		"	move.4	%0, #0		\n\t"
		"	bset	%1, %1, #0	\n\t"
		"	jmpeq.t	1f		\n\t"
		"	move.4	%0, #1		\n\t"
		"1:				\n\t"
		: "=&r" (ret), "+U4" (*spinlock)
		:
		: "memory", "cc");
	return ret;
}

/* Get some notion of the current stack.  Need not be exactly the top
   of the stack, just something somewhere in the current frame.  */
#define CURRENT_STACK_FRAME  stack_pointer
register char * stack_pointer __asm__ ("sp");

#endif /* pt-machine.h */
