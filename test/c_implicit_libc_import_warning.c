/* The implicit-libc-import warning names the PROGRAM's symbols only. A program
   that imports from libc also gets compiler-made imports (libc$fflush, which
   flushes libc's stdio at exit), and the warning used to list those too:
   "crtl does not define strfry, libc$fflush". Output is glibc's. */
#include <stdio.h>
extern char *strfry(char *s);
int main(void) {
  char b[] = "a"; printf("strfry %s\n", strfry(b));
  return 0;
}
