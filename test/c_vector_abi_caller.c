#include "c_vector_abi.h"
static void p4 (const char *n, v4si v) { printf ("%s %d %d %d %d\n", n, v[0], v[1], v[2], v[3]); }
int main (void)
{
  v4si a = { 1, 2, 3, 4 }, b = { 10, 20, 30, 40 }; v2df d = { 1.5, 2.5 }, e = { 3, 4 }; v2sf s = { 1, 2 }; v2si i = { 3, 4 }; v4sf q = { 1, 2, 3, 4 };
  p4 ("f1", f1 (b, a)); d = f2 (3, d, 2.0, e); printf ("f2 %g %g\n", d[0], d[1]);
  s = f3 (s, 2.5f); printf ("f3 %g %g\n", s[0], s[1]); i = f4 (i, i); printf ("f4 %d %d\n", i[0], i[1]);
  { struct sv v; v.v = a; v = f5 (v, 7); p4 ("f5", v.v); }
  { struct sm v; v.a = i; v.b = 5; v = f6 (v); printf ("f6 %d %d %d\n", v.a[0], v.a[1], v.b); }
  { struct sf v; v.a = s; v.b = s * 2; v = f7 (v); printf ("f7 %g %g %g %g\n", v.a[0], v.a[1], v.b[0], v.b[1]); }
  p4 ("f8", f8 (a, b, a, b, a, b, a, b, a + 1, 11, b));
  { v2si w = { 100, 200 }; printf ("f9 %d\n", f9 (5, a, 1, 2.0, w, b, 3, 4.0, w, a, 5, 6.0, w, b, 7, 8.0, w, a * 2, 9, 10.0, w)); }
  p4 ("f10", f10 (f1, a)); { struct sd x = { 2.0, 3 }; v4sf r = f11 (q, x, q + 1); printf ("f11 %g %g\n", r[0], r[3]); }
  { v8si x = { 1, 2, 3, 4, 5, 6, 7, 8 }; x = f12 (&x, 3); printf ("f12 %d %d\n", x[0], x[7]); }
  return 0;
}
