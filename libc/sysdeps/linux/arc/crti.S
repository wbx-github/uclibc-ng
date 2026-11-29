/* Dummy crti file.

   Empty, as glibc's sysdeps/generic/crti.S for its newer ports: gcc's
   crtbegin.o and crtend.o on arc run constructors and destructors from
   .init_array/.fini_array, and crt1.S passes 0 for init and fini to
   __uClibc_main.  */
