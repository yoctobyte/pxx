#include "c_objects_struct_abi.h"
int c1(struct C1 x, int k) { return x.a * 10 + k; }
int i1(int k, struct I1 x, int l) { return x.a * 10 + k + l * 100; }
int i2(int k, struct I2 x, int l) { return x.a * 10 + k + l * 100 + x.b * 1000; }
int i3(int k, struct I3 x, int l) { return x.a * 10 + k + l * 100 + x.b * 1000 + x.c * 10000; }
int d1(int k, struct D1 x, int l) { return x.d * 10 + k + l * 100; }
int di(int k, struct DI x, int l) { return x.d * 10 + k + l * 100 + x.i * 1000; }
struct C1 rc1(int k) { struct C1 r = {k}; return r; }
struct I1 ri1(int k) { struct I1 r = {k}; return r; }
struct I2 ri2(int k) { struct I2 r = {k, k + 1}; return r; }
struct I3 ri3(int k) { struct I3 r = {k, k + 1, k + 2}; return r; }
struct I6 ri6(int k, long long l, double d) { struct I6 r = {{k, l, d, k + 1, l + 1, d + 1}}; return r; }
struct D1 rd1(int k) { struct D1 r = {k + .5}; return r; }
struct F2 rf2(int k) { struct F2 r = {k + .5f, k + .25f}; return r; }
int mix(char a, struct I2 b, short c, struct I3 d, long long e, struct I1 f, double g, struct I2 h) { return a + b.a * 2 + b.b * 3 + c * 4 + d.a * 5 + d.b * 6 + d.c * 7 + (int)(e >> 32) * 8 + f.a * 9 + (int)(g * 2) * 10 + h.a * 11 + h.b * 12; }
int u1(union FF x, int k, union F1F2 y, union DS z, int l, union FI w, struct UF v, int m) { return x.b + k * 10 + y.b[1] * 100 + z.b.d * 1000 + l * 10000 + w.a * 100000 + v.u.b * 1000000 + v.c * 10000000 + m; }
union FF ruf(int k) { union FF r; r.a = k + .5f; return r; }
union F1F2 rf12(int k) { union F1F2 r; r.b[0] = k; r.b[1] = k + .5f; return r; }
union DS rds(int k) { union DS r; r.a = k + .5; return r; }
union FI rfi(int k) { union FI r; r.a = k + .5f; return r; }
struct UF ruv(int k) { struct UF r; r.u.a = k; r.c = k + .5f; return r; }
struct I3 (*pri3)(int) = ri3;
