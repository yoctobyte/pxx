#include <cstdio>
// constexpr lambdas: captures by value and by reference, generic, nested,
// returned, and as an argument of an algorithm
template <long N> struct I { static constexpr long v = N; };
constexpr int byval () { int a = 1; auto f = [a] (int k) { return a * 10 + k; }; a = 5; return f (3) + a; }
constexpr int init () { int a = 4; auto f = [x = a * 2, &r = a] { r += x; return x; }; int s = f (); return s * 100 + a; }
constexpr int mut () { int n = 0; auto f = [n] () mutable { return ++n; }; f (); f (); return f () * 10 + n; }
template <class F> constexpr int twice (F f, int x) { return f (f (x)); }
constexpr auto adder (int k) { return [k] (int x) { return x + k; }; }
constexpr int nest () { int s = 0; auto o = [&] (int n) { auto in = [&s, n] (int m) { s += n * m; }; for (int i = 1; i <= 3; ++i) in (i); }; o (2); o (10); return s; }
constexpr int gen () { auto mx = [] (auto a, auto b) { return a > b ? a : b; }; return mx (3, 7) * 10 + mx (2L, 1); }
struct P { int x; constexpr int go () const { auto f = [this] (int k) { return x * k; }; return f (6); } constexpr int go2 () const { return [*this] { return x + 1; } (); } };
template <class F> constexpr int cnt (const int *b, const int *e, F p) { int n = 0; for (; b != e; ++b) if (p (*b)) ++n; return n; }
constexpr int arr () { int lim = 2; const int a[] = { 1, 2, 3, 4 }; int n = 0; for (int v : a) if ([lim] (int q) { return q > lim; } (v)) ++n; return n; }
constexpr auto g = [] (int k) { return k * k; };
int main () {
  printf ("%ld %ld %ld\n", I<byval ()>::v, I<init ()>::v, I<mut ()>::v);
  printf ("%ld %ld %ld %ld\n", I<twice (g, 2)>::v, I<adder (4) (5)>::v, I<nest ()>::v, I<gen ()>::v);
  printf ("%ld %ld %ld %ld\n", I<P { 7 }.go ()>::v, I<P { 7 }.go2 ()>::v, I<arr ()>::v, I<g (9)>::v);
  static_assert (g (3) == 9 && nest () == 72, "");
}
