#include <stdio.h>
// classes no code path uses still have inline members that touch fields:
// each emitted member needs its class's full struct, not a forward one
struct S { int v; S(int x) : v(x) { printf("S%d\n", v); } int get() const { return v; } };
struct T { double d; void bump() { d += 1; } };
static int peek(const S &s) { return s.v; }
struct U { int a; int b; int sum() const { return a + b; } };
int main() {
  U u = {2, 3};
  printf("%d\n", u.sum());
  return 0;
}
