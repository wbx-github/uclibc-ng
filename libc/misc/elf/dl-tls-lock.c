/*
 * The lock that guards the TLS bookkeeping: module IDs, the slotinfo
 * list and the static TLS block.  It is not the lock dlopen holds over
 * the constructors, so a thread that waits on a constructor can still
 * reach its TLS.  Here rather than in ld.so, which has no locks of its
 * own; ld.so calls it through _dl_tls_lock_fn.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include <link.h>
#include <ldso.h>

#if defined(USE_TLS) && USE_TLS
#include <bits/uClibc_mutex.h>
#include <ldsodefs.h>
#include "internal/fork_hooks.h"

__UCLIBC_MUTEX_STATIC(_dl_tls_mutex, PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP);

void
attribute_hidden
_dl_tls_lock_hook (int lock)
{
	if (lock)
		__UCLIBC_MUTEX_LOCK_CANCEL_UNSAFE(_dl_tls_mutex);
	else
		__UCLIBC_MUTEX_UNLOCK_CANCEL_UNSAFE(_dl_tls_mutex);
}

/* For fork, see fork_hooks.h; data, not the function, for the weak
   reference there.  */
static void
tls_lock_fork(enum fork_hook_op op)
{
	if (op == FORK_HOOK_RESET)
		__UCLIBC_MUTEX_INIT_VAR(_dl_tls_mutex);
	else
		_dl_tls_lock_hook(op == FORK_HOOK_LOCK);
}
void (*const _dl_tls_lock_fork) (enum fork_hook_op) attribute_hidden
	= tls_lock_fork;
#endif
