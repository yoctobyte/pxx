#include "c_objects_vector_values.h"
v4f f1(int a, v4f b, int c, v2f d) { b[0] += a; b[1] += c; b[2] += d[0]; b[3] += d[1]; return b; }
v2f f2(v2f a, v8c b) { a[0] += b[0]; a[1] += b[7]; return a; }
v4i f3(v4i a, double d, v4i b) { a[0] += b[3]; a[3] += (int)d; return a; }
struct V1 g1(struct V1 a) { a.a[3] += 1; return a; }
struct V2 g2(int k, struct V2 a, struct V2 b) { a.a[2] += b.a[1] + k; a.b[3] += b.b[2] - k; return a; }
struct V4 g4(struct V4 a, struct V4 b, struct V4 c) { for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) a.a[i][j] += b.a[i][3 - j] - c.a[3 - i][j]; return a; }
struct W3 g3(struct W3 a, float f, struct W3 b) { a.a[0] += f; a.b[7] += b.b[1]; a.c[1] += b.c[0]; return a; }
struct M gm(struct M a, struct M b) { a.a[3] += b.a[0]; a.n += b.n; return a; }
struct Q gq(struct Q a, struct Q b) { a.a[1] += b.a[0]; a.d += b.d; return a; }
int many(int k, v4i a, v4i b, v4i c, v4i d, v4i e, v4i f, v4i g, v4i h, int m, v4i i, v2f j, v4i l)
{ return k + a[0] + b[1] * 2 + c[2] * 3 + d[3] * 4 + e[0] * 5 + f[1] * 6 + g[2] * 7 + h[3] * 8 + m + i[0] * 9 + i[3] * 10 + (int)j[1] * 11 + l[1] * 12 + l[2] * 13; }
int va(int n, ...)
{ va_list ap; int s = 0; va_start(ap, n);
  while (n--) { v4i a = va_arg(ap, v4i); int k = va_arg(ap, int); struct V2 b = va_arg(ap, struct V2); v8c c = va_arg(ap, v8c); struct S7 d = va_arg(ap, struct S7);
    s = s * 3 + a[0] + a[3] * 2 + k * 3 + (int)b.a[1] * 4 + b.b[3] * 5 + c[7] * 6 + d.c[0] + d.c[6]; }
  va_end(ap); return s; }
int odd(int a, int b, int c, int d, int e, int f, int g, int h, struct S6 i, struct S7 j, struct S11 k, struct S6 l)
{ return a + b + c + d + e + f + g + h + i.c[3] + i.s * 2 + j.c[4] * 3 + j.c[5] * 4 + j.c[6] * 5 + k.c[8] * 6 + k.c[9] * 7 + k.c[10] * 8 + l.c[0] + l.s * 9; }
