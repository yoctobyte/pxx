// Three small llvm shapes: a static member function (template) named
// through an object and passed on (RDFLiveness's DFG.IsRef<Use>, also
// through this->DFG), a block-scope extern reference (LoopUtils), and a
// variable whose initializer's second argument holds a literal, so the
// parentheses are no parameter list (TargetPassConfig's cl::opt).
#include <cstdio>
char G = 'x';
char &GR = G;
int f1() { extern char &GR; return GR == 'x'; }
struct G2 {
  static bool IsUse(int v) { return v == 3; }
  template <int K> static bool IsCode(int v) { return v == K; }
};
struct N { template <typename P> int mif(P p, const G2 &) const { return p(3) + p(4) * 2; } };
struct L { G2 &DFG; N *n; int f() { return n->mif(DFG.IsUse, DFG) * 10 + n->mif(DFG.IsCode<4>, DFG); } };
template <typename P> int countif(P p, int a, int b) { return p(a) + p(b); }
int f3() { G2 g; return countif(g.IsCode<4>, 4, 8) + g.IsCode<1>(1); }
struct S { const char *s; explicit S(const char *x) : s(x) {} };
struct D { const char *d; D(const char *x) : d(x) {} };
struct O { int n; O(S a, D b) : n((int)(a.s[0] + b.d[0])) {} };
static const char Nm[] = "a";
static O opt(S(Nm), D("b"));
int main() {
  G2 g; N n; L l{g, &n};
  std::printf("%d %d %d %d\n", f1(), l.f(), f3(), opt.n);
}
