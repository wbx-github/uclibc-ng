/* alloc.c
 *
 * Copyright (C) 2000-2006 Erik Andersen <andersen@uclibc.org>
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */
/*
 * Parts of the memalign code were stolen from malloc-930716.
 */

#include <features.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <sys/mman.h>
#include <malloc.h>
#include "internal/dl_malloc.h"

extern int weak_function __libc_free_aligned(void *ptr) attribute_hidden;

#ifdef L_malloc
void *malloc(size_t size)
{
	void *result;

	if (unlikely(size == 0)) {
		size++;
	}

	/* prevent Undefined Behaviour for pointer arithmetic (substract) of too big pointers
	 * see: https://gcc.gnu.org/bugzilla/show_bug.cgi?id=63303
	 * No need to check for size + sizeof(size_t) integer overflow since we already check for PTRDIFF_MAX
	 */
	if (unlikely(size > PTRDIFF_MAX)) {
		__set_errno(ENOMEM);
		return 0;
	}

#ifdef __ARCH_USE_MMU__
# define MMAP_FLAGS MAP_PRIVATE | MAP_ANONYMOUS
#else
# define MMAP_FLAGS MAP_SHARED | MAP_ANONYMOUS | MAP_UNINITIALIZED
#endif

	result = mmap((void *) 0, size + sizeof(size_t), PROT_READ | PROT_WRITE,
	              MMAP_FLAGS, 0, 0);
	if (result == MAP_FAILED) {
		__set_errno(ENOMEM);
		return 0;
	}
	* (size_t *) result = size;
	return(result + sizeof(size_t));
}
libc_dl_alias(malloc)
#endif

#ifdef L_calloc
void * calloc(size_t nmemb, size_t lsize)
{
	void *result;
	size_t size=lsize * nmemb;

	/* guard vs integer overflow, but allow nmemb
	 * to fall through and call malloc(0) */
	if (nmemb && lsize != (size / nmemb)) {
		__set_errno(ENOMEM);
		return NULL;
	}
	result = malloc(size);

#ifndef __ARCH_USE_MMU__
	/* mmap'd with MAP_UNINITIALIZED, we have to blank memory ourselves */
	if (result != NULL) {
		memset(result, 0, size);
	}
#endif
	return result;
}
#endif

#ifdef L_realloc
#pragma weak __libc_dl_malloc
#pragma weak __libc_dl_free
void *realloc(void *ptr, size_t size)
{
	void *newptr = NULL;

	if (!ptr)
		return libc_own_malloc(size);
	if (!size) {
		libc_own_free(ptr);
		return libc_own_malloc(0);
	}

	newptr = libc_own_malloc(size);
	if (newptr) {
		size_t old_size = *((size_t *) (ptr - sizeof(size_t)));
		memcpy(newptr, ptr, (old_size < size ? old_size : size));
		libc_own_free(ptr);
	}
	return newptr;
}
libc_dl_alias(realloc)
#endif

#ifdef L_free
void free(void *ptr)
{
	if (unlikely(ptr == NULL))
		return;
	if (unlikely(__libc_free_aligned != NULL)) {
		if (__libc_free_aligned(ptr))
			return;
	}
	ptr -= sizeof(size_t);
	munmap(ptr, * (size_t *) ptr + sizeof(size_t));
}
libc_dl_alias(free)
#endif

#ifdef L_memalign
#pragma weak __libc_dl_malloc
#pragma weak __libc_dl_free

#include <bits/uClibc_mutex.h>
__UCLIBC_MUTEX_INIT(__malloc_lock, PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP);

#include "internal/fork_hooks.h"
#ifdef __UCLIBC_HAS_THREADS_NATIVE__
/* For fork, see fork_hooks.h.  The lock guards only the memalign list.  */
static void malloc_fork(enum fork_hook_op op)
{
	if (op == FORK_HOOK_LOCK)
		__UCLIBC_MUTEX_LOCK_CANCEL_UNSAFE(__malloc_lock);
	else if (op == FORK_HOOK_UNLOCK)
		__UCLIBC_MUTEX_UNLOCK_CANCEL_UNSAFE(__malloc_lock);
	else
		__UCLIBC_MUTEX_INIT_VAR(__malloc_lock);
}
void (*const __malloc_fork) (enum fork_hook_op) attribute_hidden
	= malloc_fork;
#endif

#define __MALLOC_LOCK		__UCLIBC_MUTEX_LOCK(__malloc_lock)
#define __MALLOC_UNLOCK		__UCLIBC_MUTEX_UNLOCK(__malloc_lock)

/* List of blocks allocated with memalign or valloc */
struct alignlist
{
	struct alignlist *next;
	__ptr_t aligned;	/* The address that memaligned returned.  */
	__ptr_t exact;	/* The address that malloc returned.  */
};
static struct alignlist *_aligned_blocks;

/* Return memory to the heap. */
int __libc_free_aligned(void *ptr)
{
	struct alignlist *l;
	int ret = 0;

	if (ptr == NULL)
		return 0;

	__MALLOC_LOCK;
	for (l = _aligned_blocks; l != NULL; l = l->next) {
		if (l->aligned == ptr) {
			/* Mark the block as free */
			l->aligned = NULL;
			ptr = l->exact;
			ptr -= sizeof(size_t);
			munmap(ptr, * (size_t *) ptr + sizeof(size_t));
			ret = 1;
			break;
		}
	}
	__MALLOC_UNLOCK;
	return ret;
}
void * memalign (size_t alignment, size_t size)
{
	void * result;
	unsigned long int adj;

	if (unlikely(size > PTRDIFF_MAX)) {
		__set_errno(ENOMEM);
		return NULL;
	}

	if (unlikely((size + alignment - 1 < size) && (alignment != 0))) {
		__set_errno(ENOMEM);
		return NULL;
	}

	result = libc_own_malloc (size + alignment - 1);
	if (result == NULL)
		return NULL;

	adj = (unsigned long int) ((unsigned long int) ((char *) result - (char *) NULL)) % alignment;
	if (adj != 0) {
		struct alignlist *l;
		__MALLOC_LOCK;
		for (l = _aligned_blocks; l != NULL; l = l->next)
			if (l->aligned == NULL)
				/* This slot is free.  Use it.  */
				break;
		if (l == NULL) {
			l = (struct alignlist *) libc_own_malloc (sizeof (struct alignlist));
			if (l == NULL) {
				libc_own_free(result);
				result = NULL;
				goto DONE;
			}
			l->next = _aligned_blocks;
			_aligned_blocks = l;
		}
		l->exact = result;
		result = l->aligned = (char *) result + alignment - adj;
DONE:
		__MALLOC_UNLOCK;
	}

	return result;
}
libc_hidden_def(memalign)
libc_dl_alias(memalign)
#endif
