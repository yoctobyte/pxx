// A class operand of a builtin * or [] converts through its conversion
// function to a pointer ([over.built]): fmt's format_to_result (operator
// char * () const) from format_to (buf, ...) into a char array, then
// `*end = 0`, was "indirection through a non-pointer" (ranges-test).
#include <cstdio>
struct R { char *p; operator char * () const { return p; } };
struct I { int *p; operator int * () { return p; } };
int main () {
  char buf[4] = "abc";
  int v[3] = {1, 2, 3};
  R r {buf + 1};
  I i {v};
  *r = 'X';
  int s = *i + i[2];
  char c = r[1];
  std::printf ("%s %d %c\n", buf, s, c);
}
