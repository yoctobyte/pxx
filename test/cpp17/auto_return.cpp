#include <stdio.h>
// C++14 return type deduction: auto, auto&, const auto&, decltype(auto),
// void when nothing is returned; main calls twice before its body is analysed
struct P { int a; double b; };
auto later(int x) { if (x < 0) return 0; return x + 1; }
auto twice(int x) { return later(x) * 2; }
static int g = 5;
auto &gref() { return g; }
const auto &cref() { return g; }
decltype(auto) dref() { return (g); }
auto make(int a) { P p; p.a = a; p.b = a / 2.0; return p; }
auto nothing(int &x) { x++; }
auto ptr(int *arr) { return arr + 1; }
int main() {
  int arr[3] = {7, 8, 9};
  gref() = 6;
  dref() += 1;
  int k = 1;
  nothing(k);
  P p = make(9);
  printf("%d %d %d %d %g %d %d\n", twice(4), cref(), g, k, p.b, *ptr(arr), later(-3));
  return 0;
}
