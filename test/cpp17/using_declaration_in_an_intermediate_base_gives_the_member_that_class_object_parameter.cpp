#include <cstdio>
#include <cstddef>
template <class D, class Diff> struct facade {
  D operator-(Diff n) const { D t = *static_cast<const D *>(this); t.p -= n; return t; }
};
template <class D, class It, class Diff = std::ptrdiff_t> struct adaptor : facade<D, Diff> {
  adaptor() = default;
  using BaseT = typename adaptor::facade;
  It p;
  using BaseT::operator-;
  Diff operator-(const D &r) const { return p - r.p; }
};
struct pit : adaptor<pit, int **> {
  pit() = default;
  template <class U> pit(U &&u) { p = u; }
};
int main() {
  int a = 1, b = 2, c = 3; int *v[3] = {&a, &b, &c};
  pit B(v), I(v + 2);
  std::printf("%td %d\n", I - B, **(I - 1).p);
}
