/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
feupdateenv (const fenv_t *envp)
{
  fpu_control_t fpc;
  int excepts;

  /* Save the currently set exceptions.  */
  _FPU_GETCW (fpc);
  excepts = s390_get_excepts (fpc);

  /* Install new environment.  */
  fesetenv (envp);

  /* Raise the saved exceptions.  */
  feraiseexcept (excepts);

  return 0;
}
