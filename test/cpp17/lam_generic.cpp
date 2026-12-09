#include <stdio.h>
struct P { int x, y; };
struct Acc {
  int base;
  int run(int v) { auto f = [this](auto &&a, auto b) mutable { base += b; return a + base; }; return f(v, 2); }
};
template <class F> static int call2(F f) { return f(10) + f(20); }
int main() {
  int k = 2, total = 0;
  auto mul = [k](auto y) { return y * k; };
  printf("%d %.1f\n", mul(3), mul(1.5));
  auto inc = [](auto &r) { r++; };
  int i = 5; double d = 1.25; inc(i); inc(d);
  printf("%d %.2f\n", i, d);
  auto sum = [&](const auto &a, const auto &b) { total += a + b; return a + b; };
  int s1 = sum(1, 2); double s2 = sum(1.5, 2);
  printf("%d %.1f total %d\n", s1, s2, total);
  auto px = [=](const P &p, auto s) { return (p.x + p.y) * s * k; };
  P p{3, 4};
  printf("%d %ld\n", px(p, 1), px(p, 2L));
  int n = 0;
  auto cnt = [n](auto step) mutable { n += step; return n; };
  cnt(1); printf("cnt %d %d\n", cnt(5), n);
  Acc a{100};
  printf("acc %d base %d\n", a.run(7), a.base);
  printf("call2 %d\n", call2([k](auto v) { return v + k; }));
  auto outer = [k](auto x) { auto in = [x, k](auto y) { return x * 100 + y + k; }; return in(x); };
  printf("outer %d\n", outer(4));
  return 0;
}
