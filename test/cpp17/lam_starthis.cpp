#include <stdio.h>
struct Counter {
  int n = 0;
  int get() const { return n; }
  auto snap() { return [*this] { return n * 10 + get(); }; }
  auto live() { return [this] { return n * 10 + get(); }; }
  auto bump() { return [*this]() mutable { n += 5; return n; }; }
  int nested() { auto f = [*this] { return [=] { return n + 1; }(); }; n = 100; return f(); }
};
struct Big {
  int v[4];
  int copies = 0;
  Big() { for (int i = 0; i < 4; i++) v[i] = i + 1; }
  Big(const Big &o) : copies(o.copies + 1) { for (int i = 0; i < 4; i++) v[i] = o.v[i] * 2; }
  int sum() const { int s = 0; for (int i = 0; i < 4; i++) s += v[i]; return s; }
  int go() const { auto f = [*this] { return sum() * 100 + copies; }; return f(); }
};
int main() {
  Counter c;
  c.n = 3;
  auto s = c.snap();
  auto l = c.live();
  c.n = 7;
  printf("%d %d\n", s(), l());
  auto b = c.bump();
  int b1 = b(); int b2 = b();
  printf("%d %d %d\n", b1, b2, c.n);
  printf("%d %d\n", c.nested(), c.n);
  Big g;
  printf("%d\n", g.go());
  return 0;
}
