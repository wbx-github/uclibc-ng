/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fegetenv (fenv_t *envp)
{
  _FPU_GETCW (envp->__fpc);
  envp->__unused = 0;

  /* Success.  */
  return 0;
}
