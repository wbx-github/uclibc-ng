/* Examine __jmp_buf for unwinding frames.  s390 version.
   Licensed under the LGPL v2.1, see the file COPYING.LIB in this tarball.  */

#include <setjmp.h>
#include <jmpbuf-offsets.h>
#include <stdint.h>
#include <unwind.h>

/* Test if longjmp to JMPBUF would unwind the frame
   containing a local variable at ADDRESS.  */
#define _JMPBUF_UNWINDS(jmpbuf, address, demangle) \
  ((void *) (address) < (void *) demangle ((jmpbuf)->__gregs[__JB_SP_INDEX]))

/* On s390 the CFA is always 160 bytes (the register save area of the
   standard stack frame) above the actual stack pointer %r15, so
   subtract it before comparing with the stack pointer saved in the
   jmp_buf.  Otherwise the unwinder stops one frame too early and the
   cleanup handlers of a function with a minimal stack frame (e.g. the
   thread start function) are not run.  */
#define _JMPBUF_CFA_UNWINDS_ADJ(jmpbuf, context, adj) \
  _JMPBUF_UNWINDS_ADJ (jmpbuf, \
		       (void *) (_Unwind_GetCFA (context) - 32 - 2 * __WORDSIZE), \
		       adj)

#define _JMPBUF_UNWINDS_ADJ(_jmpbuf, _address, _adj) \
  ((uintptr_t) (_address) - (_adj) < _jmpbuf_sp (_jmpbuf) - (_adj))
