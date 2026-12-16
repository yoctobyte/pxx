#include <cstdio>
template <class D, class It> struct base { It I; base(It i) : I(i) {} };
struct G : base<G, int *> { G(int *p) : G::base(p) {} };
int main() {
  struct L : base<L, int *> { L(int *p) : L::base(p) {} };
  struct M : base<M, int *> { M(int *p) : base(p) {} };
  int a[2] = {4, 5};
  G g(a); L l(a + 1); M m(a);
  std::printf("%d %d %d\n", *g.I, *l.I, *m.I);
}
