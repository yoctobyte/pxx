/* SPDX-License-Identifier: Zlib */
/* The program's own FILE, typedef'd AFTER a crtl header whose auto-pulled
   source (crtl/src/stdlib.c -> stdio) defines crtl's FILE. A crtl source is a
   separate translation unit in C: the program's FILE stays a struct my_file,
   and crtl's stdio keeps its own (GRUB posix_wrap/stdio.h,
   `typedef struct grub_file FILE`). Exits 42.
   bug-c-crtl-source-typedefs-leak-into-the-program */
#include <stdlib.h>
struct my_file { int x; long pad; };
typedef struct my_file FILE;
int main (void) {
  FILE f; long v = 40;
  f.x = 2; f.pad = 0;
  return (int) (v + f.x + f.pad);
}
