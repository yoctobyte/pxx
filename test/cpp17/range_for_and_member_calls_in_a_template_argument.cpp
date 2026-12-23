#include <cstdio>
template <long N> struct I { static constexpr long v = N; };
constexpr int a1 () { const int a[] = { 1, 2, 3, 4 }; int n = 0; for (int v : a) n += v; return n; }
constexpr int a2 () { const int a[] = { 1, 2, 3, 4 }; int n = 0; for (int i = 0; i < 4; ++i) n += a[i]; return n; }
constexpr int a3 () { int a[3] = { 1, 2, 3 }; a[1] = 10; return a[0] + a[1]; }
struct Q { int x; constexpr int go () const { return x * 2; } constexpr int l () const { auto f = [this] (int k) { return x * k; }; return f (6); } constexpr int c () const { return [*this] { return x + 1; } (); } };
constexpr int q1 () { Q q {7}; return q.l (); }
constexpr int q2 () { Q q {7}; return q.c (); }
int main () { printf ("%ld %ld %ld\n", I<a1 ()>::v, I<a2 ()>::v, I<a3 ()>::v); printf ("%ld %ld %ld\n", I<Q {7}.go ()>::v, I<q1 ()>::v, I<q2 ()>::v); }
