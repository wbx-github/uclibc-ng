/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fesetenv (const fenv_t *envp)
{
  fpu_control_t fpc;

  if (envp == FE_DFL_ENV)
    fpc = _FPU_DEFAULT;
  else if (envp == FE_NOMASK_ENV)
    fpc = FPC_EXCEPTION_MASK;
  else
    fpc = envp->__fpc;
  _FPU_SETCW (fpc);

  /* Success.  */
  return 0;
}
