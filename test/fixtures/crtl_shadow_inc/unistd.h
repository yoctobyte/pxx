/* A program-side unistd.h that only works after the program's own config,
   as gnulib's does: crtl's pulled sources must not find it. */
#ifndef MY_CONFIG
#error "Please include config.h first."
#endif
#include_next <unistd.h>
