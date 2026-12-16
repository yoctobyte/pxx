#include <array>
#include <cstdio>
static int copies = 0;
struct C { int v; C(int x) : v(x) {} C(const C &o) : v(o.v) { ++copies; } };
struct Agg { C c; int n; };
struct Der : Agg { int extra = 9; };
struct F {
  std::array<unsigned long, 2> Bits{};
  constexpr F() = default;
  constexpr F(const std::array<unsigned long, 2> &B) : Bits{B} {}
};
struct H { Agg a; H(const Agg &b) : a{b} {} };
int main() {
  std::array<unsigned long, 2> b{{3, 4}};
  F f(b);
  std::array<unsigned long, 2> c{b};
  Agg q{C(5), 6};
  int c0 = copies;
  H h(q); Agg r{q}; const Agg &cr = q; Agg s{cr};
  Der d{{C(11), 12}}; Agg t{d};
  std::printf("%lu %lu %lu %d %d %d %d %d %d copies %d\n", f.Bits[0], f.Bits[1], c[1], h.a.c.v, h.a.n, r.n, s.c.v, t.c.v, t.n, copies - c0);
}
