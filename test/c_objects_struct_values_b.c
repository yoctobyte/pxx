/* no long long additions, no multiplication of doubles: Espressif's gcc uses instructions
   qemu-xtensa does not have */
#include "c_objects_struct_values.h"
struct C3 rc3(struct C3 a, int k) { a.c[0] += k; a.c[2] -= k; return a; }
struct S3 rs3(struct S3 a, struct S1 b) { a.a += b.a; a.c *= 2; return a; }
struct I2 ri2(struct I2 a, struct LL b) { a.a += (int)(b.v >> 32); a.b += (int)b.v; return a; }
struct I3 ri3(int k, struct I3 a) { a.a += k; a.b -= k; a.c *= k; return a; }
struct I4 ri4(struct I4 a, struct I4 b) { a.a += b.d; a.b += b.c; a.c += b.b; a.d += b.a; return a; }
struct D2 rd2(int k, struct D2 a, struct FI b) { a.a += k + b.f; a.b += b.i; return a; }
struct B rb(struct B a, struct C3 b) { for (int i = 0; i < 30; i++) a.a[i] += b.c[i & 1]; return a; }
struct P rp(struct P a, char k) { a.t += k; a.v -= k; return a; }
union U ru(int k, union U a) { a.i[1] += k << 20; return a; }
struct LL rll(int a, struct LL b, struct I3 c, struct LL d, int e) { b.v = (int)b.v + a + c.a + c.b * 10 + c.c * 100 + (int)d.v * 1000 + e * 10000; return b; }
int many(char a, struct I2 b, char c, struct I3 d, struct LL e, short f, struct C3 g, struct B h, struct S1 i, double j, struct I4 k)
{ return a + b.a * 2 + b.b * 3 + c * 4 + d.a * 5 + d.b * 6 + d.c * 7 + (int)e.v * 8 + f * 9 + g.c[0] * 10 + g.c[1] * 11 + g.c[2] * 12 + h.a[0] * 13 + h.a[29] * 14 + i.a * 15 + (int)j * 16 + k.a * 17 + k.d * 18; }
_Complex float cf(int k, _Complex float a, int j) { a += a; return a + (k + j - 2); }
_Complex double cd(int a, int b, int c, _Complex double d, int e) { d += d; return d + (a + b * c + e - 2); }
int va(int n, struct I3 a, ...)
{ va_list ap; int s = a.a + a.b + a.c; va_start(ap, a);
  while (n--) { struct C3 c = va_arg(ap, struct C3); struct LL l = va_arg(ap, struct LL); int i = va_arg(ap, int); struct D2 d = va_arg(ap, struct D2); struct I3 t = va_arg(ap, struct I3);
    s = s * 3 + c.c[0] + c.c[1] + c.c[2] + (int)l.v + i + (int)d.a + (int)d.b + t.a + t.b * 2 + t.c * 3; }
  va_end(ap); return s; }
struct I3 vr(struct LL a, int n, ...) { struct I3 r = {(int)a.v, n, 0}; va_list ap; va_start(ap, n); while (n--) r.c += va_arg(ap, struct I2).b; va_end(ap); return r; }
struct C3 v3(int n, ...) { struct C3 r = {{0, 0, 0}}; va_list ap; va_start(ap, n); while (n--) { struct C3 t = va_arg(ap, struct C3); r.c[0] += t.c[0]; r.c[1] = t.c[1]; r.c[2] -= t.c[2]; } va_end(ap); return r; }
