 ;
 ; Port of uClibc for TMS320C6000 DSP architecture
 ; Copyright (C) 2004 Texas Instruments Incorporated
 ; Author of TMS320C6000 port: Aurelien Jacquiot
 ;
 ; This program is free software; you can redistribute it and/or modify it
 ; under the terms of the GNU Library General Public License as published by
 ; the Free Software Foundation; either version 2 of the License, or (at your
 ; option) any later version.
 ;
 ; This program is distributed in the hope that it will be useful, but WITHOUT
 ; ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 ; FITNESS FOR A PARTICULAR PURPOSE. See the GNU Library General Public License
 ; for more details.
 ;
 ; You should have received a copy of the GNU Library General Public License
 ; along with this program; if not, see <http://www.gnu.org/licenses/>.
 ;
#define __ASSEMBLY__

#include <asm/errno.h>
#include <sys/syscall.h>

	.global __clone
	.global	clone
	.global	__errno_location

 ; int clone(int (*fn)(void *arg), void *child_stack, int flags, void *arg,
 ;	    int *parent_tidptr, void *newtls, int *child_tidptr)
 ; arg and the variable arguments are on the stack.

__clone:
	LDW .D2T2	*+B15[1],B7	; arg, kept in B7 across the syscall
	LDW .D2T1	*+B15[2],A7	; parent_tidptr
	LDW .D2T1	*+B15[3],A8	; newtls
	LDW .D2T2	*+B15[4],B6	; child_tidptr
	NOP     4
	MV .L2X	A4,B1		; sanity check arguments, no NULL function
||	MV .S2	B4,B2		; or stack pointer
||	MV .D2	B4,B9
||	MV .D1	A4,A9		; backup fn and child_stack pointers
  [!B1]	ZERO .L2	B2

  [!B2]	B .S2	__syscall_error
||[!B2] MVK .S1	-EINVAL,A4	; __syscall_error negates it
	NOP	5

	MV .D1	A6,A4		; get flags as arg0, arg1 is the new stack
||	AND .D2	~7,B4,B4

	; do the system call
||	MVK .S2	__NR_clone,B0
	MV .D1	A7,A6		; clone (flags, sp, ptid, ctid, tls)
0:
#ifndef	_TMS320C6400_PLUS
  	MVC .S2     CSR,B2
	CLR .S2     B2,0,0,B1
	MVC .S2     B1,CSR
	MVC .S2     IFR,B1
	SET .S2     B1,6,6,B1
	MVC .S2     B1,ISR
	MVC .S2     B2,CSR
	NOP
#else
	SWE
#endif

	MV .D2	B9,B4		; restore child stack

||	CMPEQ .L1	0,A4,A2
||	CMPLT .L2X	A4,0,B2

   [B2]	B .S2	__syscall_error	; if syscall < 0, it is an error
	NOP	5
   [A2] B .S2X	A9		; branch to function
|| [A2] MV .D1X	B7,A4		; set arg (B7 is preserved by syscall)
  [!A2] B .S2	B3		; otherwise (syscall result > 0) returns directly
   [A2]	ADDKPC .S2	__return_thread,B3, 4

__return_thread:
	; exit only this thread; _exit is exit_group
	MVK .S2	__NR_exit,B0
#ifndef	_TMS320C6400_PLUS
	MVC .S2     CSR,B2
	CLR .S2     B2,0,0,B1
	MVC .S2     B1,CSR
	MVC .S2     IFR,B1
	SET .S2     B1,6,6,B1
	MVC .S2     B1,ISR
	MVC .S2     B2,CSR
	NOP
#else
	SWE
#endif

__syscall_error:
	; B14 is still the caller's; the PLT call needs libc's
	NEG .S1	A4,A4
||	SUB .D2	B15,16,B15
	STW .D2T1	A4,*+B15(8)
	STW .D2T2	B3,*+B15(12)
	STW .D2T2	B14,*+B15(16)
	LDW .D2T2	*+B14($DSBT_index(__c6xabi_DSBT_BASE)),B14
	NOP	4
	CALLP .S2	__errno_location,B3
	LDW .D2T1	*+B15(8),A5
	LDW .D2T2	*+B15(12),B3
	LDW .D2T2	*+B15(16),B14
	NOP	4
	STW .D1T1	A5,*A4
||	MVK .L1	-1,A4
||	ADDK .S2	16,B15
	BNOP .S2	B3,5

.set clone, __clone
