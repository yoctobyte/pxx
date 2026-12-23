#include <cstdio>
// floating locals, fields and elements in constant evaluation, in each place
// that takes a constant
struct F { float a; constexpr F (float x) : a (x) {} constexpr int n () const { return (int) (a * 2.5f); } };
constexpr int f () { F x (3.0f); x.a += 1; return x.n (); }
constexpr int q () { double a[2] = { 1.5, 2.5 }; a[0] *= 2; return (int) (a[0] + a[1]); }
constexpr double root (double x) { double r = x; for (int i = 0; i < 40; ++i) r = (r + x / r) / 2; return r; }
constexpr int t () { float z = 0; int n = 0; if (z) n += 1; if (!z) n += 2; z = 0.25f; if (z) n += 4; bool b = z; n += b ? 8 : 0; while (z) z -= 0.125f, n += 16; return n; }
constexpr int inc () { double d = 1; d++; ++d; double e = d--; float g = 0.1f; return (int) (e * 100 + d * 10) + (g == 0.1 ? 1 : 0) + (g == 0.1f ? 2 : 0); }
constexpr double mx (double a, double b) { return a > b ? a : b; }
constexpr double pick (const double *p, int n) { double m = p[0]; for (int i = 1; i < n; i++) m = mx (m, p[i]); return m; }
constexpr long arr () { double v[4] = { 1, 7.25, 3 }; return (long) (pick (v, 4) * 100); }
template <long N> struct I { static constexpr long v = N; };
template <int N> int g () { return N; }
template <int N> using A = char[N];
template <int N> constexpr int V = N + 1;
int a[f ()]; struct M { char a[f ()]; };
enum E { X = f (), Y };
struct B { unsigned a : f (); };
struct alignas (f () + 6) L { char c; };
constexpr int x = f ();
static_assert (f () == 10, "x");
int main () {
  printf ("%ld %d %d %d\n", I<f ()>::v, g<f ()> (), (int) sizeof a, (int) sizeof (M));
  B b; b.a = 1023; b.a++;
  printf ("%d %d %u %d %d %d %ld\n", X, Y, b.a, (int) alignof (L), (int) sizeof (A<f ()>), V<f ()>, I<x>::v);
  switch (x) { case f (): puts ("yes"); break; default: puts ("no"); }
  printf ("%ld %ld %ld %ld %ld\n", I<q ()>::v, I<(long) (root (2) * 1e9)>::v, I<t ()>::v, I<inc ()>::v, I<arr ()>::v);
}
