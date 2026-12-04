/* A program that defines NULL before crtl's stddef.h (GRUB's mm.h does).
   crtl's guard was then set with stddef's `#ifndef NULL` body skipped, and a
   crtl impl pulled into the compile (string.c, whose strerrordesc_np returns
   NULL) saw the guard and no NULL: "undeclared identifier 'NULL'". The
   program's own NULL must survive the pull: sizeof(NULL) is 8 with 0L.
   bug-c-a-program-defined-null-hides-null-from-a-pulled-crtl-impl */
#ifndef NULL
# define NULL 0L
#endif
#include <stddef.h>
#include <string.h>
#include <stdio.h>

int main(void)
{
  printf("%s %d\n", strerror(2) ? "msg" : "none", (int)sizeof(NULL));
  return NULL != 0;
}
