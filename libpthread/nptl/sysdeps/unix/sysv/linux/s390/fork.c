#include <sched.h>
#include <signal.h>
#include <sysdep.h>
#include <tls.h>

/* s390 uses CLONE_BACKWARDS2: the kernel expects
   clone(child_stack, flags, parent_tid, child_tid, tls).  */
#define ARCH_FORK() \
  INLINE_SYSCALL (clone, 5,						     \
		  0, CLONE_CHILD_SETTID | CLONE_CHILD_CLEARTID | SIGCHLD,    \
		  NULL, &THREAD_SELF->tid, NULL)

#include "../fork.c"
