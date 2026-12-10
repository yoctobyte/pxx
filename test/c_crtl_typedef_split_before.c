/* SPDX-License-Identifier: Zlib */
/* The same as c_crtl_typedef_split_after.c, with the program's FILE typedef'd
   BEFORE the crtl header. Exits 42.
   bug-c-crtl-source-typedefs-leak-into-the-program */
struct my_file { int x; long pad; };
typedef struct my_file FILE;
#include <stdlib.h>
int main (void) {
  FILE f;
  f.x = 40; f.pad = 2;
  return f.x + (int) f.pad;
}
