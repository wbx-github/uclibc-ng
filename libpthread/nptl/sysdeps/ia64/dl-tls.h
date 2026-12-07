/* Thread-local storage handling in the ELF dynamic linker.  IA-64 version.
   Copyright (C) 2002-2014 Free Software Foundation, Inc.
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
   License along with the GNU C Library.  If not, see
   <http://www.gnu.org/licenses/>.  */

#ifndef _IA64_DL_TLS_H
#define _IA64_DL_TLS_H 1

/* On IA-64 __tls_get_addr takes the module and the offset, there is no
   tls_index.  */
#define GET_ADDR_ARGS		size_t m, size_t offset
#define GET_ADDR_MODULE		m
#define GET_ADDR_OFFSET		offset

#define DONT_USE_TLS_INDEX	1

extern void *__tls_get_addr (size_t m, size_t offset);

/* Value used for dtv entries for which the allocation is delayed.  */
#define TLS_DTV_UNALLOCATED	((void *) -1l)

#endif
