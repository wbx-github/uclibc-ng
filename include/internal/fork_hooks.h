/*
 * Locks of libc that fork takes in the parent, so that the child gets
 * the data they guard in a consistent state, and resets in the child,
 * where the threads that may have held them are gone.
 *
 * Each lock's owner provides a hook as data, and fork refers to it
 * weakly (there, not here), so that a static program links in only the
 * parts it uses.
 *
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#ifndef _FORK_HOOKS_H
#define _FORK_HOOKS_H	1

enum fork_hook_op
{
	FORK_HOOK_LOCK,		/* in the parent, before fork */
	FORK_HOOK_UNLOCK,	/* in the parent, after fork */
	FORK_HOOK_RESET		/* in the child */
};

/* fork takes the TLS lock, the locks of the stdio list, then malloc's,
   the order in which the code nests them.  Locks held while code of
   the program runs are only reset: dlopen's, which dlopen and dlclose
   hold over constructors and destructors, and that of
   dl_iterate_phdr, held over its callbacks.  Taking them could wait
   for a thread that waits for fork, as __unregister_atfork does.  */
extern void (*const _dl_tls_lock_fork) (enum fork_hook_op) attribute_hidden;
extern void (*const __malloc_fork) (enum fork_hook_op) attribute_hidden;
extern void (*const _dl_mutex_fork) (enum fork_hook_op) attribute_hidden;
extern void (*const _dl_iterate_phdr_reset) (void) attribute_hidden;

#endif
