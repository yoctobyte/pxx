// reference members and pointer differences in constant evaluation
#include <cstdio>
template <long N> struct I { static constexpr long v = N; };
struct S { int a = 1; int b = 2; constexpr void up () { ++a; } };
struct R { S &s; int &n; constexpr int operator() (int k) { s.b += k; n = n + 1; s.up (); return n; } };
constexpr int f1 () { S s; int n = 5; R r {s, n}; r (10); int q = r (20); return s.a * 10000 + s.b * 100 + n * 10 + q; }
struct C { int &r; constexpr C (int &x) : r (x) {} constexpr void add (int k) const { r += k; } };
constexpr int f2 () { int t = 3; C c (t); c.add (4); C d = c; d.add (10); return t; }
struct V { const char *p; const char *e; constexpr V (const char *s) : p (s), e (s) { while (*e) ++e; } };
constexpr V gv ("hello");
constexpr V make () { V v ("abcdef"); v.p += 2; return v; }
struct W { S s; int k; }; constexpr void deep (W &w) { S &q = w.s; q.a = 40; w.s.b = q.a + 1; int &z = q.b; z++; w.k = z; }
constexpr int f4 () { W w {S {}, 0}; deep (w); return w.s.a * 10000 + w.s.b * 100 + w.k; }
constexpr int swp () { int a = 1, b = 2; auto sw = [] (int &x, int &y) { int t = x; x = y; y = t; }; sw (a, b); return a * 10 + b; }
constexpr int cap () { int a = 1; auto inc = [&a] (int k) { a += k; }; inc (4); inc (5); return a; }
int main () {
  printf ("%ld %ld %ld\n", I<f1 ()>::v, I<f2 ()>::v, I<f4 ()>::v);
  constexpr V m = make ();
  printf ("%ld %ld %d\n", I<gv.e - gv.p>::v, I<m.e - m.p>::v, *m.p);
  printf ("%d %d\n", swp (), cap ());
}
