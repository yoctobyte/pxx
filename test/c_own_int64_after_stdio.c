/* SPDX-License-Identifier: Zlib */
/* A program's own `typedef long long int64_t` after <stdio.h>. glibc's stdio.h
   exposes no int64_t, so gcc compiles this; crtl's reaches <stdint.h> through
   <sys/types.h>, where int64_t is `long` on LP64. Same width, only the rank
   differs: the program's own wins. A genuinely different type (`int`) is still
   refused. Prints 5.
   bug-crtl-int64-t-is-long-long-where-glibc-lp64-uses-long */
#include <stdio.h>
typedef long long int64_t;
typedef unsigned long long uint64_t;
int main (void) {
  int64_t x = 2; uint64_t y = 3;
  printf ("%lld\n", x + (int64_t) y);
  return 0;
}
