/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#include "fenv_private.h"

int
fegetexceptflag (fexcept_t *flagp, int excepts)
{
  fpu_control_t fpc;

  _FPU_GETCW (fpc);
  /* Store the exception flags (merged with the dxc if valid).  */
  *flagp = s390_get_excepts (fpc) & excepts & FE_ALL_EXCEPT;

  return 0;
}
