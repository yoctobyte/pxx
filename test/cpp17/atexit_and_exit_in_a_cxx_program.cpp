// atexit() and exit() in a C++ program. pxx imports libc for C++, and
// libc.so has no atexit (glibc keeps it in libc_nonshared.a): the program
// died with "symbol lookup error: undefined symbol: atexit". exit() was
// glibc's, which never drains the pxx runtime's table, so static
// destructors did not run on an explicit exit. Handlers and destructors run
// in reverse order of registration and construction, mixed.
#include <cstdio>
#include <cstdlib>
struct S {
  char c;
  S(char x) : c(x) { printf("ctor %c\n", c); }
  ~S() { printf("dtor %c\n", c); }
};
static void one() { printf("handler one\n"); }
static void two() { printf("handler two\n"); }
S a('a');
int main(int argc, char**) {
  std::atexit(one);
  static S l('l');
  atexit(two);
  printf("main %d\n", argc);
  if (argc > 0) std::exit(3);
  return 0;
}
