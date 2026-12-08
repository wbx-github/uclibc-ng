/*
 * Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
 */

#include <sysdep.h>

#ifndef __NR_vfork
/* No vfork so use fork instead */
# define __NR_vfork __NR_fork
#endif

/* pid_t vfork(void).  The child shares our stack, so we must not touch
   it: no stack frame, the return address stays in LR.  */
ENTRY (__vfork)
	DO_CALL (__NR_vfork)
	PSEUDO_RET
END (__vfork)
.hidden __vfork

weak_alias(__vfork,vfork)
libc_hidden_def(vfork)
