/*
 * Lazy binding trampoline for ia64
 * Ported from GNU libc
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

/* Copyright (C) 2000-2025 Free Software Foundation, Inc.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library.  If not, see
   <https://www.gnu.org/licenses/>.  */

#include <features.h>

/* PLT0 enters here with
	r15 = index of the R_IA64_IPLTLSB reloc in .rela.IA_64.pltoff
	r16 = the struct elf_resolve *, from the PLT reserve
	gp  = gp of the loader, from the PLT reserve
	b0  = return address into the caller
   and the arguments of the real call in the first eight stacked
   registers and f8-f15, the address for a returned struct in r8, and
   r9-r11 left alone as glibc does.  Keep those, have
   _dl_linux_resolver bind the PLT slot, and enter the function through
   it, with its gp.

   The ABI never passes more than eight arguments in registers, so
   taking eight inputs keeps them all.  f8-f15 go to the stack, in the
   frame we make and the 16-byte scratch area of our caller.  */

#define FRAME_SIZE	(16 * 8)

	.text
	.align	32
	.global	_dl_linux_resolve#
	.hidden	_dl_linux_resolve#
	.type	_dl_linux_resolve#, @function
	.proc	_dl_linux_resolve#
_dl_linux_resolve:
	{ .mmi
	  .prologue
	  .save ar.pfs, r40
	  alloc loc0 = ar.pfs, 8, 6, 2, 0
	  /* Leave the 16-byte scratch area of our own frame: f8 at
	     sp + 16, f9 at sp + 32 and so on, once sp is lowered.  */
	  adds r2 = -(FRAME_SIZE - 16), r12
	  adds r3 = -(FRAME_SIZE - 32), r12
	}
	{ .mii
	  .fframe FRAME_SIZE
	  adds r12 = -FRAME_SIZE, r12
	  .save rp, loc1
	  mov loc1 = b0
	  .body
	  mov loc2 = r8		/* the address for a returned struct */
	  ;;
	}
	{ .mii
	  mov loc3 = r9
	  mov loc4 = r10
	  mov loc5 = r11
	}
	{ .mmi
	  stf.spill [r2] = f8, 32
	  stf.spill [r3] = f9, 32
	  mov out0 = r16
	  ;;
	}
	{ .mmi
	  stf.spill [r2] = f10, 32
	  stf.spill [r3] = f11, 32
	  shl out1 = r15, 4
	  ;;
	}
	{ .mmi
	  stf.spill [r2] = f12, 32
	  stf.spill [r3] = f13, 32
	  /* A reloc is 24 bytes: index * 16 + index * 8.  */
	  shladd out1 = r15, 3, out1
	  ;;
	}
	{ .mmb
	  stf.spill [r2] = f14
	  stf.spill [r3] = f15
	  br.call.sptk.many b0 = _dl_linux_resolver#
	}
	{ .mii
	  /* The bound PLT slot: entry point and gp.  */
	  ld8 r17 = [ret0], 8
	  adds r2 = 16, r12
	  adds r3 = 32, r12
	  ;;
	}
	{ .mmi
	  ld8 gp = [ret0]
	  ldf.fill f8 = [r2], 32
	  mov b6 = r17
	  ;;
	}
	{ .mmi
	  ldf.fill f9 = [r3], 32
	  ldf.fill f10 = [r2], 32
	  mov b0 = loc1
	  ;;
	}
	{ .mmi
	  ldf.fill f11 = [r3], 32
	  ldf.fill f12 = [r2], 32
	  mov r8 = loc2
	  ;;
	}
	{ .mmi
	  ldf.fill f13 = [r3], 32
	  ldf.fill f14 = [r2], 32
	  mov r9 = loc3
	  ;;
	}
	{ .mii
	  ldf.fill f15 = [r3], 32
	  mov r10 = loc4
	  mov r11 = loc5
	}
	{ .mib
	  .restore sp
	  adds r12 = FRAME_SIZE, r12
	  mov ar.pfs = loc0
	  /* Jump to the function, returning to the caller.  */
	  br.sptk.many b6
	  ;;
	}
	.endp	_dl_linux_resolve#
	.size	_dl_linux_resolve#, . - _dl_linux_resolve#
