/* Alpha has no integer divide instruction, and gcc calls these helpers
   instead.  libc.so exports only the signed ones; the unsigned ones come
   from ld.so, which every dynamic program has.  ld.so needs them itself
   as well.  */
#include <libc/sysdeps/linux/alpha/reml.S>

	.hidden __reml
