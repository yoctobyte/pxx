#include <cstdio>
// constant evaluation that writes through references, fields and *this
constexpr void set (int &r) { r = 5; }
constexpr int a1 () { int x = 1; set (x); return x; }
constexpr int a2 () { int x = 1; int &r = x; r = 7; return x; }
constexpr int a3 () { int x = 1; const int &r = x; x = 9; return r; }
constexpr void two (int &p, int &q) { p = 3; q = q + 1; }
constexpr int a4 () { int x = 1; two (x, x); return x; }
constexpr int bump (int &r) { return r++; }
constexpr int a5 () { int x = 4; int y = bump (x); return x * 10 + y; }
struct P { int a; int b;
  constexpr void seta (int v) { a = v; }
  constexpr P &setb (int v) { this->b = v; return *this; }
  constexpr int sum () const { return a + b; } };
constexpr int b1 () { P p {1, 2}; p.a = 10; return p.sum (); }
constexpr int b2 () { P p {1, 2}; p.seta (20); p.setb (3); return p.sum (); }
constexpr void fill (P &p) { p.a = 100; p.seta (p.a + 1); p.b += 4; }
constexpr int b3 () { P p {1, 2}; fill (p); return p.a * 1000 + p.b; }
constexpr int b4 () { P p {1, 2}; P q = p; q.a = 50; return p.a * 100 + q.a; }
constexpr int b5 () { P p {1, 2}; P &r = p; r.a = 6; return p.a; }
struct Q { P p; int n; constexpr void go () { p.a = 8; p.setb (9); n = p.sum (); } };
constexpr int c1 () { Q q {{1, 2}, 0}; q.go (); return q.n * 100 + q.p.b; }
constexpr int c2 () { Q q {{1, 2}, 0}; P o {5, 6}; q.p = o; o.a = 0; return q.p.sum (); }
union U { int i; const char *s; constexpr U (int v = 0) : i (v) {} constexpr U (const char *t) : s (t) {} };
struct H { int kind; U u; constexpr int on (int v) { kind = 1; u = U (v); return 0; } };
constexpr H run () { H h = H {0, U {}}; h.on (42); return h; }
struct Ctr { int n; constexpr Ctr () : n (0) {} constexpr void inc () { ++n; } };
constexpr int d1 () { Ctr c; for (int i = 0; i < 6; ++i) c.inc (); return c.n; }
struct B { int z; constexpr void adv (int k) { z += k; } };
struct D : B { int w; constexpr D () : B {3}, w (1) {} constexpr void both () { adv (4); w = z; } };
constexpr int d2 () { D d; d.both (); return d.w * 10 + d.z; }
template <int N> struct I { static constexpr int v = N; };
int main () {
  constexpr H h = run ();
  int k = 0;
  if constexpr (run ().kind == 1) k = 1;
  printf ("%d %d %d %d %d\n", I<a1 ()>::v, I<a2 ()>::v, I<a3 ()>::v, I<a4 ()>::v, I<a5 ()>::v);
  printf ("%d %d %d %d %d\n", I<b1 ()>::v, I<b2 ()>::v, I<b3 ()>::v, I<b4 ()>::v, I<b5 ()>::v);
  printf ("%d %d %d %d %d %d %d\n", I<c1 ()>::v, I<c2 ()>::v, I<h.u.i>::v, h.kind, k, I<d1 ()>::v, I<d2 ()>::v);
}
