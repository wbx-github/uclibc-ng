/*
 * libc's own malloc, realloc, free and memalign under names that a malloc
 * the program brings along does not replace (ld.so's calloc is its
 * malloc and memset).  ld.so allocates its data with them once NPTL
 * has handed them over (see init.c), so that no malloc of the program
 * runs under the TLS lock that fork holds; and the functions call each
 * other through them, so that they stay on their own heap.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#ifndef _DL_MALLOC_H
#define _DL_MALLOC_H	1

#include <stdlib.h>
#include <malloc.h>

extern __typeof (malloc) __libc_dl_malloc attribute_hidden;
extern __typeof (realloc) __libc_dl_realloc attribute_hidden;
extern __typeof (free) __libc_dl_free attribute_hidden;
extern __typeof (memalign) __libc_dl_memalign attribute_hidden;

/* For the calls between the functions, in files that refer to the names
   weakly: a static program may bring malloc and free of its own and
   still link calloc of libc, which then calls them as before.  */
#define libc_own_malloc \
	(&__libc_dl_malloc != NULL ? __libc_dl_malloc : malloc)
#define libc_own_free \
	(&__libc_dl_free != NULL ? __libc_dl_free : free)
#define libc_dl_alias(name)	strong_alias (name, __libc_dl_##name)

#endif
