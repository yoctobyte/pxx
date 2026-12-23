#include "c_vector_abi.h"
v4si f1 (v4si a, v4si b) { return a - b; }
v2df f2 (int k, v2df a, double x, v2df b) { return a * x + b * k; }
v2sf f3 (v2sf a, float x) { return a * x; }
v2si f4 (v2si a, v2si b) { return a * b; }
struct sv f5 (struct sv a, int k) { a.v *= k; return a; }
struct sm f6 (struct sm a) { a.a += a.b; a.b = 9; return a; }
struct sf f7 (struct sf a) { struct sf r; r.a = a.b; r.b = a.a + 1; return r; }
v4si f8 (v4si a, v4si b, v4si c, v4si d, v4si e, v4si f, v4si g, v4si h, v4si i, int k, v4si j) { return a + b * 2 + c * 3 + d * 4 + e * 5 + f * 6 + g * 7 + h * 8 + i * 9 + j * k; }
int f9 (int n, ...) { va_list ap; int s = 0, i; va_start (ap, n); for (i = 0; i < n; i++) { v4si v = va_arg (ap, v4si); s = s * 3 + v[0] + v[3]; s += va_arg (ap, int); s += (int) va_arg (ap, double); { v2si w = va_arg (ap, v2si); s += w[1]; } } va_end (ap); return s; }
v4si f10 (v4si (*p) (v4si, v4si), v4si a) { return p (a, a + 1) * p (a * 3, a); }
v4sf f11 (v4sf a, struct sd s, v4sf b) { return a * (float) s.d + b * (float) s.l; }
v8si f12 (v8si *a, int k) { return *a * k; }
