/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fedisableexcept (int excepts)
{
  fpu_control_t fpc, old;

  excepts &= FE_ALL_EXCEPT;
  _FPU_GETCW (fpc);
  old = (fpc & FPC_EXCEPTION_MASK) >> FPC_EXCEPTION_MASK_SHIFT;
  fpc &= ~(excepts << FPC_EXCEPTION_MASK_SHIFT);
  _FPU_SETCW (fpc);

  return old;
}
