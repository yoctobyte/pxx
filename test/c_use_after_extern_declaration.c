/* The legal twin of c_use_before_declaration_fail.c: an `extern` above
   the use declares the name, the definition comes later.
   bug-c-use-before-declaration-accepted */
#include <stdio.h>
extern int later;
int f(void) { return later + 1; }
int later = 41;
int main(void) { printf("%d\n", f()); return 0; }
