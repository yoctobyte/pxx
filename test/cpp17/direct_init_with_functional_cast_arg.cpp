// T x (U (a, b), c): a direct initialization whose first argument is a
// functional cast, not a function declaration with a parameter of type U
// (gcc constraint-manager.cc, access-diagram.cc, diagnostic-show-locus.cc,
// tree-loop-distribution.cc, gimple-match-exports.cc). Real declarations
// with parenthesized declarators still declare.
#include <stdio.h>
struct B { int lo, hi; B(int a, bool c) : lo(a), hi(c ? 1 : 0) {} };
struct R { int s; R(B b, int k) : s(b.lo + b.hi + k) {} };
struct Sz { int w, h; Sz(int a, int b) : w(a), h(b) {} };
struct Tb { int n; Tb(Sz z) : n(z.w * z.h) {} };
struct Src { int c; int cols() const { return c; } };
struct Op { int v; }; struct Cond { int x; Cond(int a, int b) : x(a + b) {} }; struct M { int r; M(Cond c) : r(c.x) {} };
int f(int (a), int (*g)(int)) { return g(a); } int twice(int x) { return 2 * x; }
int main() { int c = 3; R r (B (c, c == 3), 4); Src btm{5}; Tb t (Sz (btm.cols (), 2)); Op o{6}; Op *op = &o; M m (Cond (op->v, 1));
  int (arr)[2] = {1, 2}; R (*fp) = &r; printf("%d %d %d %d %d %d\n", r.s, t.n, m.r, arr[1], fp->s, f(4, twice)); }
