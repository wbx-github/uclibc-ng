/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
feclearexcept (int excepts)
{
  fpu_control_t fpc;

  /* Mask out unsupported bits/exceptions.  */
  excepts &= FE_ALL_EXCEPT;

  _FPU_GETCW (fpc);
  /* Clear the relevant bits.  */
  fpc &= ~(excepts << FPC_FLAGS_SHIFT);
  if ((fpc & FPC_NOT_FPU_EXCEPTION) == 0)
    /* Clear the given exceptions in the dxc-field, too.  */
    fpc &= ~(excepts << FPC_DXC_SHIFT);
  _FPU_SETCW (fpc);

  return 0;
}
