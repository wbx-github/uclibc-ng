/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fesetmode (const femode_t *modep)
{
  fpu_control_t fpc, fpc_new;

  _FPU_GETCW (fpc);
  if (modep == FE_DFL_MODE)
    fpc_new = _FPU_DEFAULT;
  else
    fpc_new = *modep;
  /* Only the exception masks and the rounding mode are control modes,
     keep the current flags and dxc.  */
  fpc_new = (fpc_new & (FPC_EXCEPTION_MASK | FPC_RM_MASK))
	    | (fpc & (FPC_FLAGS_MASK | FPC_DXC_MASK));
  _FPU_SETCW (fpc_new);

  return 0;
}
