/* <inttypes.h> pulls crtl's impl, whose own <stddef.h> runs with a temporary
   NULL in place, so it set crtl's guard and skipped its NULL; the temporary was
   then undefined, and the program's later <stdlib.h> found the guard set and
   no NULL: "undeclared identifier 'NULL'" (106 of cmake 3.31.9's C units, via
   KWIML's int.h). The NULL must survive. Pairs with
   c_program_defined_null_before_crtl.c (a program's own NULL first).
   bug-c-inttypes-before-stdlib-loses-null */
#include <inttypes.h>
#include <stdlib.h>
#include <stdio.h>

int main(void)
{
  void *p = NULL;
  printf("%d %d\n", p == NULL, (int)imaxabs(-7));
  return 0;
}
