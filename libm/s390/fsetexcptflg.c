/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fesetexceptflag (const fexcept_t *flagp, int excepts)
{
  fpu_control_t fpc;

  excepts &= FE_ALL_EXCEPT;
  _FPU_GETCW (fpc);
  /* Install the new exception flags, do not raise them.  */
  fpc &= ~(excepts << FPC_FLAGS_SHIFT);
  if ((fpc & FPC_NOT_FPU_EXCEPTION) == 0)
    fpc &= ~(excepts << FPC_DXC_SHIFT);
  fpc |= (*flagp & excepts) << FPC_FLAGS_SHIFT;
  _FPU_SETCW (fpc);

  return 0;
}
