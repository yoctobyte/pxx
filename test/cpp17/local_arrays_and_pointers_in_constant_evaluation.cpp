#include <cstdio>
// local arrays, pointers into them, and range-for in constant evaluation
template <long N> struct I { static constexpr long v = N; };
constexpr int sum () { const int a[] = { 1, 2, 3, 4 }; int n = 0; for (int v : a) n += v; return n; }
constexpr int wr () { int a[3] = { 1, 2 }; a[1] = 10; a[2] += 5; ++a[0]; for (int &r : a) r *= 2; return a[0] * 10000 + a[1] * 100 + a[2]; }
constexpr int sort () { int a[6] = { 5, 3, 9, 1, 7, 2 }; for (int i = 0; i < 6; ++i) for (int j = i + 1; j < 6; ++j) if (a[j] < a[i]) { int t = a[i]; a[i] = a[j]; a[j] = t; } int r = 0; for (int v : a) r = r * 10 + v; return r; }
constexpr int primes (int n) { bool c[100] = {}; int k = 0; for (int i = 2; i < n; ++i) { if (c[i]) continue; ++k; for (int j = i * i; j < n; j += i) c[j] = true; } return k; }
constexpr const int *find (const int *b, const int *e, int x) { while (b != e && *b != x) ++b; return b; }
constexpr long pos () { int a[5] = { 4, 8, 15, 16, 23 }; return find (a, a + 5, 16) - a; }
constexpr void copy (char *d, const char *s) { while ((*d++ = *s++)) ; }
constexpr int str () { char b[8] = {}; copy (b, "hello"); int n = 0; for (const char *p = b; *p; p++) n = n * 3 + (*p - 'a'); return n * 10 + (int) __builtin_strlen (b); }
constexpr void swp (int *a, int *b) { int t = *a; *a = *b; *b = t; }
constexpr int ptr () { int x = 1, y = 2; swp (&x, &y); int *p = &x; *p += 5; return x * 10 + y; }
struct Buf { int d[4]; int n; constexpr Buf () : d {}, n (0) {} constexpr void push (int v) { d[n++] = v; } constexpr int at (int i) const { return d[i]; } constexpr const int *begin () const { return d; } constexpr const int *end () const { return d + n; } };
constexpr int buf () { Buf b; b.push (3); b.push (4); b.push (5); int s = 0; for (int v : b) s = s * 10 + v; return s * 10 + b.at (3); }
struct P { int x, y; }; constexpr int pts () { P p[2] = { { 1, 2 }, { 3, 4 } }; p[1].x = 9; P *q = p; ++q; q->y += 1; return p[0].y * 100 + p[1].x * 10 + p[1].y; }
constexpr int m2 () { int m[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } }; m[1][2] = 7; int s = 0; for (auto &r : m) for (int v : r) s += v; return s; }
struct Q { int x; constexpr int go () const { auto f = [this] (int k) { return x * k; }; return f (6); } constexpr int c () const { return [*this] { return x + 1; } (); } };
struct Tab { int t[8]; constexpr Tab () : t () { for (int i = 0; i < 8; ++i) t[i] = i * i; } }; constexpr Tab tab;
constexpr int un () { int a[4] = {}; for (int i = 0; i < 4; i++) a[i] = i; int i = 0; int r = a[i++]; r += a[i++] * 10; return r * 10 + i; }
int main () {
  printf ("%ld %ld %ld %ld\n", I<sum ()>::v, I<wr ()>::v, I<sort ()>::v, I<primes (100)>::v);
  printf ("%ld %ld %ld %ld\n", I<pos ()>::v, I<str ()>::v, I<ptr ()>::v, I<buf ()>::v);
  printf ("%ld %ld %ld %ld\n", I<pts ()>::v, I<m2 ()>::v, I<Q { 7 }.go ()>::v, I<Q { 7 }.c ()>::v);
  printf ("%ld %d %ld\n", I<tab.t[5]>::v, tab.t[7], I<un ()>::v);
}
