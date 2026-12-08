/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fesetexcept (int excepts)
{
  fpu_control_t fpc;

  _FPU_GETCW (fpc);
  fpc |= (excepts & FE_ALL_EXCEPT) << FPC_FLAGS_SHIFT;
  _FPU_SETCW (fpc);

  return 0;
}
