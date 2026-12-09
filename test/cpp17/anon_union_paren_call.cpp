#include <stdio.h>
#include <string.h>
// anonymous union members are members of the enclosing class (libstdc++
// basic_string's _M_local_buf), and a parenthesized callee is still a call
// ((std::min)(a, b) in basic_string.h)
struct t {
  int k;
  union { char buf[8]; long cap; };
  struct { int x, y; } pt;
  union { short h; union { unsigned char lo; int wide; }; };
  char *data() { return buf; }
};
namespace n {
template <class T> const T &mn(const T &a, const T &b) { return b < a ? b : a; }
int sq(int x) { return x * x; }
}
int main() {
  t a;
  a.k = 1;
  strcpy(a.data(), "hey");
  a.pt.x = 2;
  printf("%s %d %zu\n", a.buf, a.pt.x, sizeof(t));
  a.cap = 0x41;
  a.wide = 0x142;
  printf("%c %d %d\n", a.buf[0], a.lo, (int)sizeof a.h);
  long x = 5, y = 3;
  printf("%ld %d\n", (n::mn)(x, y), (n::sq)(4));
  return 0;
}
