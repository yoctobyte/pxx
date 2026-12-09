#include <stdio.h>
// functional casts and T{...}: an aggregate T{x} is list-initialised (it
// used to recurse until the stack ran out), a scalar T(x) / T{x} through a
// typedef keeps its operand, and T() / T{} are a value-initialised zero
typedef unsigned long ul;
typedef int I;
struct P { int a, b; P(int x, int y) : a(x), b(y) {} };
struct L { int k; };
struct F {
  F() {}
  F(const F &) { printf("copy "); }
  F(F &&) { printf("move "); }
  template <class T> F(T &&t) { printf("tmpl%d ", t.k); }
};
static int h(L &&t) { return t.k; }
static int lg(long n) { return (int)ul(n) - 1; }
template <class T> T zero() { return T{}; }
template <class T> T zero2() { return T(); }
int main() {
  P p = P{1, 2};
  L a = L{4};
  F f = L{6};
  F g(L{7});
  int i = int{7};
  double d = double{};
  printf("\n%d %d %d %d %d %g\n", p.a, p.b, a.k, h(L{5}), i, d);
  printf("%d %d %lu %ld %d\n", lg(9), I(3.7), ul(), zero<long>(), zero2<int>());
  return 0;
}
