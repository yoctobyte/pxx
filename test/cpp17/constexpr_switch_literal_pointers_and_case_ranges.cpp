// switch, pointers into a literal and implicit default construction in constant
// evaluation; a GNU case range at run time matched only its first value
#include <cstdio>
template <long N> struct I { static constexpr long v = N; };
constexpr int sw (int c) { int r = 0; switch (c) { case 1: r = 10; break; case 2: case 3: r += 5; case 4: r += 100; break; default: r = -1; } return r; }
constexpr int sr (int c) { switch (c) { case 1 ... 5: return 1; case 'a': { int q = 3; return q; } } return 9; }
constexpr int loop () { int n = 0; for (int i = 0; i < 6; ++i) { switch (i) { case 2: continue; case 4: n += 100; break; default: ++n; } n += 1000; } return n; }
struct Bits { unsigned d = 1u << 4; char f[4] = {' '}; constexpr void set (unsigned t) { d = (d & ~7u) | t; } constexpr unsigned type () const { return d & 7; } };
struct Spec : Bits { int w = 0, p = -1; };
constexpr int spec () { Spec s; s.set (3); s.w += 7; return s.type () * 1000 + s.w * 10 + s.p + (s.d >> 4); }
constexpr long str () { const char *b = "12:"; const char *e = b + 3; int v = 0; while (b != e && *b >= '0' && *b <= '9') v = v * 10 + (*b++ - '0'); return v * 10 + (e - b); }
constexpr int adv (const char *&p, const char *e) { int v = 0; do { v = v * 10 + (*p - '0'); ++p; } while (p != e && *p != 'x'); return v; }
constexpr int str2 () { const char *s = "407x9"; int a = adv (s, s + 5); return a * 1000 + s[1]; }
int rt (int c) { switch (c) { case 1 ... 5: return 1; case 7: return 2; } return 9; }
int main () {
  printf ("%ld %ld %ld %ld %ld %ld\n", I<sw (1)>::v, I<sw (2)>::v, I<sw (3)>::v, I<sw (4)>::v, I<sw (8)>::v, I<loop ()>::v);
  printf ("%ld %ld %ld %ld %ld %ld\n", I<sr (3)>::v, I<sr ('a')>::v, I<sr (6)>::v, I<spec ()>::v, I<str ()>::v, I<str2 ()>::v);
  printf ("%d %d %d %d\n", rt (1), rt (3), rt (5), rt (6));
}
