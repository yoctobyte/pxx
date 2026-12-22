// a constexpr constructor: its body runs, its arguments are evaluated once,
// and a member initializer reads the members before it
#include <cstdio>
template <long N> struct I { static constexpr long v = N; };
struct A { int n; int m; constexpr A (int k) : n (0), m (k) { while (k > 0) { ++n; --k; } } constexpr int get () const { return n * 10 + m; } };
constexpr int a1 () { A a (3); return a.n; }
constexpr A ca (4);
constexpr int cnt (int &x) { return x++; }
struct Two { int p, q; constexpr Two (int v) : p (v), q (v + 1) {} };
constexpr int a2 () { int x = 5; Two t (x++); return t.p * 100 + t.q * 10 + x; }
constexpr int a3 () { int x = 5; Two t (cnt (x)); return t.p * 100 + t.q * 10 + x; }
struct Base { int b; constexpr Base (int v) : b (0) { b = v * 2; } };
struct Der : Base { int d; constexpr Der (int v) : Base (v), d (1) { d = b + 1; } };
constexpr int a4 () { Der d (4); return d.d * 100 + d.b; }
struct Agg { int z; }; struct D2 : Agg { int w; constexpr D2 () : Agg {3}, w (1) {} };
constexpr int a5 () { D2 d; return d.z * 10 + d.w; }
struct Def { int i = 3; int j; constexpr Def () : j (i + 1) {} constexpr Def (int k) : Def () { j = k; } };
constexpr int a6 () { Def d; Def e (9); return d.i * 1000 + d.j * 100 + e.i * 10 + e.j; }
struct Str { const char *s; unsigned long n; constexpr Str (const char *p) : s (p), n (0) { while (p[n]) ++n; } constexpr void skip (int k) { s += k; n -= k; } };
constexpr long a7 () { Str s ("hello"); s.skip (2); return s.n * 1000 + s.s[0]; }
constexpr Str gs ("abcd");
struct Nb { unsigned d = 5; int n; constexpr Nb () : n (2) {} }; struct Nm : Nb { int k = 1; }; struct No : Nb { int q; constexpr No () : q (3) {} }; struct Np { Nm m; No o; };
constexpr int f7 () { Np p; Nm m; p.o.d += 1; return p.m.d * 1000 + p.m.n * 100 + p.o.d * 10 + p.o.q + m.k; }
int main () {
  printf ("%ld\n", I<f7 ()>::v);
  printf ("%ld %ld %ld %ld\n", I<a1 ()>::v, I<ca.n>::v, I<ca.get ()>::v, (long) sizeof (char[gs.n]));
  printf ("%ld %ld %ld %ld %ld %ld\n", I<a2 ()>::v, I<a3 ()>::v, I<a4 ()>::v, I<a5 ()>::v, I<a6 ()>::v, I<a7 ()>::v);
}
