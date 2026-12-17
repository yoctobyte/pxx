// A member function of a local class may read a constant local of the
// enclosing function: not an odr-use ([basic.def.odr]/4), so its value.
// The emitted code named the other function's local: "undeclared
// identifier 'l648_lim' used as value" (fmt core-test's buffer_size in
// throwing_iterator::operator=).
#include <cstdio>
int f (int x) {
  constexpr int lim = 256;
  static const int slim = 7;
  const long big = 1L << 40;
  enum E { A = 3 };
  constexpr E e = A;
  struct S {
    int *c;
    int g () { return ++*c > lim ? -1 : lim + slim; }
    static int h () { return lim * 2 + (int) (big >> 38) + e; }
  };
  int k = x;
  S s {&k};
  return s.g () + S::h ();
}
int main () { std::printf ("%d %d\n", f (3), f (300)); }
