/* long double through printf and strtold, and strtod/strtof on hard input */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <float.h>
typedef long double L;
#ifndef N
#define N 150
#endif
static unsigned long long s = 88172645463325252ULL;
static unsigned long long rnd (void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
static unsigned long long H = 1469598103934665603ULL;
static void add (const void *p, int n) { const unsigned char *b = p; while (n--) H = (H ^ *b++) * 1099511628211ULL; }
static L mk (int k)
{
  L v = 0; unsigned char b[16] = { 0 }; unsigned long long m = rnd () | (1ULL << 63); unsigned short e;
  switch (k % 5) { case 0: e = 16383 - 30 + rnd () % 100; break; case 1: e = 1 + rnd () % 32766; break; case 2: e = 0; m = rnd () >> (1 + rnd () % 63); break; case 3: e = 16383 + rnd () % 20; m &= ~0ULL << (rnd () % 64); break; default: e = 16383 - rnd () % 20; m &= ~0ULL << (rnd () % 64); }
  if (rnd () & 1) e |= 0x8000;
  memcpy (b, &m, 8); memcpy (b + 8, &e, 2); memcpy (&v, b, 16); return v;
}
static char big[70000], t[70000];
int main (int argc, char **argv)
{
  int v = argc > 1, n = 0;
  static const char *f[] = { "%Lf", "%Le", "%Lg", "%La", "%.0Lf", "%.0Le", "%.25Lg", "%.20Le", "%.21Lg", "%.3LA", "%#.0Lf", "%#Lg", "%+030.5Lf", "%-40.10LEx", "%.1La", "%.0La", "%.14La", "%.700Lf", "%.18LG", "%.9Lf", "%.1Lg" };
  static const char *hard[] = { "1e23", "1.7976931348623157e308", "1.7976931348623158e308", "1.7976931348623159e308", "2.2250738585072014e-308", "2.2250738585072011e-308", "4.9e-324", "2.4703282292062327e-324", "2.4703282292062328e-324", "123456789012345678901234567890", "9007199254740993", "9007199254740993.0000000000000000000000000000000000000000001", "0x1.00000000000008p0", "0x1.000000000000080001p+0", "0x.8p-1074", "0x1.8p-1074", "0x1.fffffffffffff8p1023", "0x1.ffffffp0", "0x1.00000000000000008p0", "0x1.0000000000000001p0", "0x1.00000000000000018p0", "0x1p-16446", "0x1.1p-16446", "1.18973149535723176502e+4932", "1.18973149535723176509e+4932", "3.6e-4951", "1.8e-4951", "1.9e-4951", "3.36210314311209350626e-4932", "1e5000", "-1e-5000", "1e999999999999", "0e999999999999", "-0", "0x", "0xp3", "1e", "1e+", ".", "-.", ".5.5", "1.", "00012.50e-1z", "inf", "-INFINITY", "infinit", "nan", "-nan(12)", "nan(", " \t+7", "3.4028235677973366e38", "3.4028235677973365e38", "1.17549429e-38", "1.1754943e-38", "1.17549432e-38", "3.362103143112093506e-4932", "3.3621031431120935062e-4932", "7e-46", "7.1e-46", "16777217", "16777217.0000000001", "8.5e-46", "0.000000000000000000000000000000000000000000000000000000000000000000000000001e75" };
  for (int i = 0; i < N; i++) {
    L x = i == 0 ? 0.0L : i == 1 ? -0.0L : i == 2 ? 1e4932L * 10 : i == 3 ? -1e4932L * 10 : i == 4 ? LDBL_MAX : i == 5 ? LDBL_TRUE_MIN : i == 6 ? 9.5L : i == 7 ? 0.5L : i == 8 ? 2.5L : i == 9 ? 0xf.8p0L : mk (i), y;
    const char *ff = f[(i * 7 + i / 21) % 21];
    int r = snprintf (big, sizeof big, ff, x);
    add (big, strlen (big)); add (&r, 4);
    if (v) printf ("%d %s %s\n", i, ff, big);
    snprintf (big, sizeof big, i & 1 ? "%.20Le" : i & 2 ? "%.17Le" : "%La", x);
    y = strtold (big, 0); add (&y, 10);
    { double d = strtod (big, 0); float g = strtof (big, 0); add (&d, 8); add (&g, 4); if (v) printf ("  %s %.21Lg %a %a\n", big, y, d, g); }
  }
  for (int i = 0; i < (int) (sizeof hard / sizeof *hard); i++) {
    char *e1, *e2, *e3; int a, b, c;
    errno = 0; double d = strtod (hard[i], &e1); a = errno; errno = 0; float g = strtof (hard[i], &e2); b = errno; errno = 0; L l = strtold (hard[i], &e3); c = errno;
    printf ("%s %a %d %d %a %d %d %La %d %d\n", hard[i], d, (int) (e1 - hard[i]), a, g, (int) (e2 - hard[i]), b, l, (int) (e3 - hard[i]), c);
  }
  /* exact halfway points of doubles and long doubles, and just off them */
  for (int i = 0; i < 300; i++) {
    unsigned long long m = (rnd () | (1ULL << 63)) & ~0ULL << 11; union { unsigned long long u; double d; } u; u.u = rnd () & 0x7fffffffffffffffULL;
    if (i & 1) u.u &= 0x801fffffffffffffULL;
    if (u.d - u.d != 0) continue;
    union { unsigned long long u; double d; } w; w.u = u.u + 1;
    L h = ((L) u.d + (L) w.d) / 2; double d; (void) m;
    int k = snprintf (t, sizeof t, "%.1150Lf", h);
    d = strtod (t, 0); add (&d, 8); n += d == u.d;
    strcpy (t + k, "0000001"); d = strtod (t, 0); add (&d, 8); n += d == w.d;
  }
  { float a; double b; L c; int k = sscanf ("0.1 0.1 0.1 junk", "%f %lf %Lf", &a, &b, &c); printf ("%d %a %a %La\n", k, a, b, c); }
  printf ("%d %d %d %Lg %Lg %Lg %d\n", LDBL_MANT_DIG, LDBL_DIG, LDBL_MAX_EXP, LDBL_MAX, LDBL_MIN, LDBL_EPSILON, LDBL_TRUE_MIN > 0);
  printf ("%.21Lg %d %.3Lf|%8.2Lf|%s\n", 1.0L / 3, 7, 2.5L, -1.005L, "end");
  printf ("%d %llx\n", n, H);
  return 0;
}
