#include <stdio.h>
// glibc data from C++: stdout/stderr are glibc's objects (copy-relocated),
// and `#define stdout stdout` leaves a paint marker the lexer must skip
int main(int argc, char **argv) {
  if (argc > 0) try { printf("one\n"); } catch (...) { }
  fputs("two\n", stdout);
  fprintf(stdout, "%s %d\n", "three", 3);
  fflush(stdout);
  fputs("", stderr);   // a reference to glibc's stderr, printing nothing
  setvbuf(stdout, nullptr, _IOFBF, 0);
  printf("four %s\n", stdout == stderr ? "same" : "distinct");
  return 0;
}
