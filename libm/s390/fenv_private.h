/* Copyright (C) 2000-2016 Free Software Foundation, Inc.
   s390 version, adapted for uClibc-ng.

   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.
*/

#ifndef _S390_FENV_PRIVATE_H
#define _S390_FENV_PRIVATE_H 1

#include <fenv.h>
#include <fpu_control.h>

/* Layout of the floating point control register (fpc):
   bits 0-4   (0xF8000000) IEEE exception masks (trap enable),
   bits 8-12  (0x00F80000) IEEE exception flags,
   bits 16-23 (0x0000FF00) data exception code (DXC),
   bits 30-31 (0x00000003) binary rounding mode.  */
#define FPC_EXCEPTION_MASK		0xF8000000
#define FPC_FLAGS_MASK			0x00F80000
#define FPC_DXC_MASK			0x0000FF00
#define FPC_RM_MASK			0x00000003
#define FPC_EXCEPTION_MASK_SHIFT	24
#define FPC_FLAGS_SHIFT			16
#define FPC_DXC_SHIFT			8

/* Bits 6, 7 of the DXC byte are zero if the last data exception was an
   IEEE exception; bits 0-5 then correspond to the flag bits.  */
#define FPC_NOT_FPU_EXCEPTION		0x300

/* The exception bits currently set in the flags and (if valid) the
   DXC field of FPC.  */
static __inline__ int
s390_get_excepts (fpu_control_t fpc)
{
  int res = (fpc >> FPC_FLAGS_SHIFT) & FE_ALL_EXCEPT;

  if ((fpc & FPC_NOT_FPU_EXCEPTION) == 0)
    res |= (fpc >> FPC_DXC_SHIFT) & FE_ALL_EXCEPT;
  return res;
}

#endif /* _S390_FENV_PRIVATE_H */
