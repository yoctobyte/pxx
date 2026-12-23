#include <stdio.h>
#include <string.h>
#include <math.h>
typedef long double L;
static unsigned long long s = 88172645463325252ULL;
static unsigned long long rnd (void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
static unsigned long long H;
static void add (const char *f, L x, L y, L v)
{
  unsigned char b[10]; memcpy (b, &v, 10);
  if (v != v) memset (b, 0x55, 10);
  for (int i = 0; i < 10; i++) H = (H ^ b[i]) * 1099511628211ULL;
#ifdef V
  unsigned char a[10], c[10]; memcpy (a, &x, 10); memcpy (c, &y, 10);
  printf ("%s ", f); for (int i = 9; i >= 0; i--) printf ("%02x", a[i]); printf (" "); for (int i = 9; i >= 0; i--) printf ("%02x", c[i]); printf (" = ");
  for (int i = 9; i >= 0; i--) printf ("%02x", b[i]); printf ("\n");
#endif
}
static L mk (int k)
{
  static const L sp[] = { 0.0L, -0.0L, 1.0L, -1.0L, 0.5L, -0.5L, 1.5L, 2.5L, -2.5L, 0x1p-16445L, 0x1p-16382L, 0x1p63L, 0x1.8p62L, 1e4000L, 4.0L, 9.0L, 0x1.fffffffffffffffep0L, 0x1.fffffffffffffffep1L, 0x0.fffffffffffffffp-16382L };
  if (k < 19) return sp[k];
  if (k == 19) return 1.0L / 0.0L; if (k == 20) return -1.0L / 0.0L; if (k == 21) return 0.0L / 0.0L;
  L v; unsigned char b[16] = { 0 }; unsigned long long m = rnd () | (1ULL << 63); unsigned short e;
  if (k & 1) e = 16383 - 5 + rnd () % 75; else e = 1 + rnd () % 32700;
  if (rnd () & 1) e |= 0x8000;
  if (k % 7 == 0) m &= ~0ULL << (rnd () & 63);
  memcpy (b, &m, 8); memcpy (b + 8, &e, 2); memcpy (&v, b, 16); return v;
}
int main (void)
{
  for (int i = 0; i < 600; i++) {
    L x = mk (i < 484 ? i % 22 : i), y = mk (i < 484 ? i / 22 : i + 1), ip; int e = 0;
#define T(n, ex) H = 1469598103934665603ULL
    add ("sqrt", x, y, sqrtl (x)); add ("fabs", x, y, fabsl (x)); add ("floor", x, y, floorl (x)); add ("ceil", x, y, ceill (x));
    add ("round", x, y, roundl (x)); add ("trunc", x, y, truncl (x)); add ("fmod", x, y, fmodl (x, y));
    { L z = frexpl (x, &e); if (x - x != 0) e = 0; add ("frexp", x, y, z); add ("frexpe", x, y, e); }
    { L z = modfl (x, &ip); add ("modf", x, y, z); add ("modfi", x, y, ip); }
    add ("copysign", x, y, copysignl (x, y)); add ("ldexp", x, y, ldexpl (x, (int) (rnd () % 40000) - 20000)); add ("ldexp2", x, y, ldexpl (x, (int) (rnd () % 100) - 50));
    if (fabsl (x) < 0x1p62L) { add ("lrint", x, y, lrintl (x)); add ("llround", x, y, llroundl (x)); }
    add ("bf", x, y, __builtin_fabsl (x)); add ("bs", x, y, __builtin_sqrtl (x));
    add ("cls", x, y, isinf (x) * 1000 + isnan (x) * 100 + isfinite (x) * 10 + !!__builtin_isnormal (x));
    add ("fpc", x, y, __builtin_fpclassify (1, 2, 3, 4, 5, x)); add ("cmp", x, y, __builtin_isless (x, y) + 2 * __builtin_isgreaterequal (x, y));
  }
  printf ("%llx\n", H);
  return 0;
}
