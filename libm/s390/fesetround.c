/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fesetround (int round)
{
  fpu_control_t fpc;

  if ((round | FPC_RM_MASK) != FPC_RM_MASK)
    /* ROUND is not a valid rounding mode.  */
    return 1;

  _FPU_GETCW (fpc);
  fpc = (fpc & ~FPC_RM_MASK) | round;
  _FPU_SETCW (fpc);

  return 0;
}
