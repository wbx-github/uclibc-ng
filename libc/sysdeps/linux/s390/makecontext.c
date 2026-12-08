/* Create new context.  s390 (64-bit) version.
   Copyright (C) 2001-2016 Free Software Foundation, Inc.

   The GNU C Library is free software; you can redistribute it and/or
   modify it under the terms of the GNU Lesser General Public
   License as published by the Free Software Foundation; either
   version 2.1 of the License, or (at your option) any later version.

   The GNU C Library is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Lesser General Public License for more details.

   You should have received a copy of the GNU Lesser General Public
   License along with the GNU C Library; if not, see
   <http://www.gnu.org/licenses/>.  */

#include <stdarg.h>
#include <ucontext.h>

/* This implementation can handle any ARGC value but only
   normal integer type parameters.  Parameters of type float,
   double, complex and structure with sizes 0, 2, 4 or 8
   won't work.
   makecontext sets up a stack and the registers for the
   context.  The stack looks like this:
           size                         offset
    %r15 ->    +-----------------------+
             8 | back chain (zero)     |  0
             8 | reserved              |  8
           144 | save area for (*func) | 16
               +-----------------------+
           n*8 | overflow parameters   | 160
               +-----------------------+
   The registers are set up like this:
     %r2-%r6: parameters 1 to 5
     %r8    : (*func) pointer
     %r9    : uc_link pointer
     %r14   : return address to __start_context
     %r15   : stack pointer.  */

extern void __start_context (void) attribute_hidden;

void
__makecontext (ucontext_t *ucp, void (*func) (void), int argc, ...)
{
  unsigned long *sp;
  va_list ap;
  int i;

  sp = (unsigned long *) (((unsigned long) ucp->uc_stack.ss_sp
			   + ucp->uc_stack.ss_size) & -8L);

  /* Set the return address to trampoline.  */
  ucp->uc_mcontext.gregs[14] = (long) __start_context;

  /* Set register parameters.  */
  va_start (ap, argc);
  for (i = 0; (i < argc) && (i < 5); i++)
    ucp->uc_mcontext.gregs[2 + i] = va_arg (ap, long);

  /* The remaining arguments go to the overflow area.  */
  if (argc > 5)
    {
      sp -= argc - 5;
      for (i = 5; i < argc; i++)
	sp[i - 5] = va_arg (ap, long);
    }
  va_end (ap);

  /* Make room for the save area and set the backchain.  */
  sp -= 20;
  *sp = 0;

  /* Pass (*func) to __start_context in %r8.  */
  ucp->uc_mcontext.gregs[8] = (long) func;

  /* Pass ucp->uc_link to __start_context in %r9.  */
  ucp->uc_mcontext.gregs[9] = (long) ucp->uc_link;

  /* Set stack pointer.  */
  ucp->uc_mcontext.gregs[15] = (long) sp;
}

weak_alias (__makecontext, makecontext)
