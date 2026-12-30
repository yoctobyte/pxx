/* c_objects_struct_abi_a.c calls, _b.c defines; tools/c_objects_cross.sh links them */
#ifdef __clang__
extern int printf(const char *, ...);
#else
#include <stdio.h>
#endif
struct C1 { char a; }; struct I1 { int a; }; struct I2 { int a, b; }; struct I3 { int a, b, c; }; struct I6 { int a[6]; };
struct D1 { double d; }; struct DI { double d; int i; }; struct F2 { float a, b; };
union FF { float a, b; }; union F1F2 { float a; float b[2]; }; union DS { double a; struct D1 b; }; union FI { float a; int b; };
struct UF { union FF u; float c; };
int c1(struct C1 x, int k); int i1(int k, struct I1 x, int l); int i2(int k, struct I2 x, int l); int i3(int k, struct I3 x, int l); int d1(int k, struct D1 x, int l); int di(int k, struct DI x, int l);
struct C1 rc1(int); struct I1 ri1(int); struct I2 ri2(int); struct I3 ri3(int); struct I6 ri6(int, long long, double); struct D1 rd1(int); struct F2 rf2(int);
int mix(char a, struct I2 b, short c, struct I3 d, long long e, struct I1 f, double g, struct I2 h);
int u1(union FF x, int k, union F1F2 y, union DS z, int l, union FI w, struct UF v, int m);
union FF ruf(int); union F1F2 rf12(int); union DS rds(int); union FI rfi(int); struct UF ruv(int);
extern struct I3 (*pri3)(int);
