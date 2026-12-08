/* Thread-local storage handling in the ELF dynamic linker.  s390 version.
   Copyright (C) 2003-2016 Free Software Foundation, Inc.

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

/* Type used for the representation of TLS information in the GOT.  */
typedef struct
{
  unsigned long int ti_module;
  unsigned long int ti_offset;
} tls_index;

/* Returns the address of the TLS variable described by TI.  */
extern void *__tls_get_addr (tls_index *ti);

/* The s390 ABI calls __tls_get_offset instead of __tls_get_addr.
   It gets the offset of the tls_index relative to the GOT pointer in
   %r12 and returns the offset of the variable relative to the thread
   pointer.  */
extern unsigned long __tls_get_offset (unsigned long got_offset);

/* Value used for dtv entries for which the allocation is delayed.  */
#define TLS_DTV_UNALLOCATED	((void *) -1l)
