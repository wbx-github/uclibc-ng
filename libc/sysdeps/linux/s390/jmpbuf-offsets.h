/* Private macros for accessing __jmp_buf contents.  s390 version.
   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.  */

/* Offsets (in bytes) into __jmp_buf, see bits/setjmp.h.  */
#define __JB_GPR6	0
#define __JB_GPR7	8
#define __JB_GPR8	16
#define __JB_GPR9	24
#define __JB_GPR10	32
#define __JB_GPR11	40
#define __JB_GPR12	48
#define __JB_GPR13	56
#define __JB_GPR14	64
#define __JB_GPR15	72
#define __JB_FPR8	80
#define __JB_FPR9	88
#define __JB_FPR10	96
#define __JB_FPR11	104
#define __JB_FPR12	112
#define __JB_FPR13	120
#define __JB_FPR14	128
#define __JB_FPR15	136

/* Index of the stack pointer (%r15) in __gregs.  */
#define __JB_SP_INDEX	9

#ifndef __ASSEMBLER__
#include <setjmp.h>
#include <stdint.h>

static inline uintptr_t __attribute__ ((unused))
_jmpbuf_sp (__jmp_buf jmpbuf)
{
  return (uintptr_t) jmpbuf->__gregs[__JB_SP_INDEX];
}

/* Helper for generic ____longjmp_chk(). */
#define JB_FRAME_ADDRESS(buf) \
  ((void *) _jmpbuf_sp (buf))
#endif
