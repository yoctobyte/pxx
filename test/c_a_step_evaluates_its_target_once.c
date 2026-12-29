/* ++, -- and compound assignments of _Bool, bitfield, vector and other targets with side effects */
#include <stdio.h>
typedef int v4 __attribute__((vector_size(16)));
struct S { _Bool b; unsigned f:5; double d; long double l; short h; }; static int n; static struct S s[4]; static struct S *nx(void) { return &s[n++]; }
int main(void) { v4 a[3] = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; int i = 0; a[i++] += a[1]; printf("%d %d %d\n", i, a[0][0], a[1][0]); a[i++] *= 2; printf("%d %d %d\n", i, a[1][0], a[2][0]);
  nx()->b++; printf("%d %d %d\n", n, s[0].b, s[1].b); nx()->f++; printf("%d %d %d\n", n, s[1].f, s[2].f); nx()->f += 3; printf("%d %d %d\n", n, s[2].f, s[3].f); n = 0; nx()->b--; printf("%d %d %d\n", n, s[0].b, s[1].b); nx()->b |= 1; printf("%d %d\n", n, s[1].b); nx()->d += 1.5; printf("%d %g\n", n, s[2].d); nx()->l++; printf("%d %Lg\n", n, s[3].l); n = 0; nx()->h <<= 2; --nx()->h; printf("%d %d\n", n, s[1].h);
  double d[3] = { 0 }; i = 0; d[i++] += 2; d[i++]++; d[i++] -= 0.5; printf("%d %g %g %g\n", i, d[0], d[1], d[2]); struct S *p = s; p++->f++; printf("%d %d %d\n", (int)(p - s), s[0].f, s[1].f); s[(n = 2, n++)].f--; printf("%d %d\n", n, s[2].f); struct { struct { unsigned k:3, m:3; } in; } q[2] = { 0 }, *r = q; (r++)->in.m--; printf("%d %d %d\n", (int)(r - q), q[0].in.m, q[1].in.m); int k = (n = 1, nx()->f++); k = k * 10 + nx()->b++; printf("%d %d\n", n, k); return 0; }
