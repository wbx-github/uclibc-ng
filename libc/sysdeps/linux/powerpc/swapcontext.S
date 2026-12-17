/* Save current context and jump to a new one.
   Copyright (C) 2002-2026 Free Software Foundation, Inc.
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

#include <sysdep.h>
#include <sys/syscall.h>
#include "ucontext_i.h"

/* The kernel saves and restores the registers, the floating point,
   AltiVec or SPE state, and the signal mask.  */

	.section ".text"
	.hidden __swapcontext
ENTRY (__swapcontext)
	li	r5,_UC_SIZE
	DO_CALL (__NR_swapcontext)
	bso-	cr0,1f
	/* The kernel does not set the return value on success.  */
	li	r3,0
	blr
1:
	b	__syscall_error
END (__swapcontext)

weak_alias (__swapcontext, swapcontext)
