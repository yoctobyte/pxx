#include <stdio.h>
// = default special members (never emitted: undefined _ZN3vecC1Ev, the
// destructor, the copy/move constructor and assignment), and the implicit
// move constructor and copy/move assignment done member by member (a struct
// copy skipped the members' own operator=; the implicit move was a copy)
struct base { long *p; int k; base() : p(0), k(4) {} ~base() { printf("~base\n"); } };
class vec : protected base { public: int m = 2; vec() = default; ~vec() = default; int get() { return k + m; } };
struct plain { int z = 6; plain() = default; plain(int a) : z(a) {} };
template <class T> struct tv : base { T t = 3; tv() = default; };
struct cp { int a = 1; base b; cp() = default; cp(const cp &) = default; cp &operator=(const cp &) = default; };
static int dflt_main() { { vec v; plain p; plain q(1); tv<int> w; printf("%d %d %d %d\n", v.get(), p.z, q.z, w.t + w.k); }
 cp x; x.a = 9; x.b.k = 8; cp y(x); cp z; z = x; printf("%d %d %d %d\n", y.a, y.b.k, z.a, z.b.k); return 0; }
struct M { int v = 0; M() {} M(const M &o) : v(o.v + 100) {} M(M &&o) : v(o.v + 1000) { o.v = -1; } M &operator=(const M &o) { v = o.v + 10; return *this; } M &operator=(M &&o) { v = o.v + 20; o.v = -2; return *this; } };
struct I { M m; int k = 1; };
static int imp_main() { I a; a.m.v = 5; I b(a); I c; c = a; I d(static_cast<I &&>(a)); I e; e = static_cast<I &&>(b); printf("%d %d %d %d %d %d\n", b.m.v, c.m.v, d.m.v, a.m.v, e.m.v, b.m.v); return 0; }
int main() { dflt_main(); imp_main(); return 0; }
