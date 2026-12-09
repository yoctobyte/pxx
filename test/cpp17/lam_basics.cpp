#include <stdio.h>
struct S { int v; S(int x) : v(x) { printf("S%d\n", v); } S(const S &o) : v(o.v) { printf("copyS%d\n", v); } ~S() { printf("~S%d\n", v); } };
struct Acc {
  int base;
  int add(int x) { auto f = [this](int y) { return base + y; }; return f(x); }
  int add2(int x) { auto g = [=] { return base * 2 + x; }; return g(); }
};
template <class F> static int apply(F f, int x) { return f(x); }
int main() {
  int a = 3, b = 4;
  auto plain = [] { return 7; };
  auto byval = [a](int k) { return a * k; };
  auto byref = [&b](int k) { b += k; };
  auto dflt = [=](int k) { return a + b + k; };
  auto dref = [&] { a++; b++; };
  printf("%d %d\n", plain(), byval(5));
  byref(10); printf("b %d\n", b);
  printf("dflt %d\n", dflt(1));
  dref(); printf("a %d b %d\n", a, b);
  int n = 0;
  auto counter = [n]() mutable { return ++n; };
  counter(); printf("counter %d n %d\n", counter(), n);
  auto init = [m = a * 10] { return m; };
  printf("init %d\n", init());
  Acc acc{100};
  printf("acc %d %d\n", acc.add(5), acc.add2(5));
  printf("apply %d\n", apply([b](int x) { return x - b; }, 50));
  {
    S s(1);
    auto cs = [s] { return s.v; };
    printf("cs %d\n", cs());
  }
  auto nested = [a](int x) { auto in = [a, x] { return a * 100 + x; }; return in(); };
  printf("nested %d\n", nested(9));
  return 0;
}
