/* the C half of test_cdecl_methods_and_const_records.pas */
typedef struct { int a, b; } I2; typedef struct { long long a, b, c; } L3; typedef struct { double a, b; } D2;
typedef struct { float a, b, c; } F3; typedef struct { double a; int b; } DI; typedef struct { char a[3]; } C3;
int c2(int k, I2 x, int l) { return k + x.a * 10 + l * 100 + x.b * 1000; }
int c3(int k, L3 x, int l) { return k + x.a * 10 + l * 100 + x.c * 1000; }
int c4(int k, D2 x, int l) { return k + x.a * 10 + l * 100 + x.b * 1000; }
int c5(int k, F3 x, int l) { return k + x.a * 10 + l * 100 + x.c * 1000; }
int c6(int k, DI x, int l) { return k + x.a * 10 + l * 100 + x.b * 1000; }
int c7(int k, C3 x, int l) { return k + x.a[0] * 10 + l * 100 + x.a[2] * 1000; }
int cp(int k, const L3 *x, D2 y, const D2 *z) { return k + x->a * 10 + x->c * 100 + y.b * 1000 + z->a * 10000; }
/* a method: the object first */
int m1(int (*f)(void *, double, int, float), void *self) { return f(self, 2.5, 3, 0.5f); }
int m2(double (*f)(void *, D2, L3, int), void *self) { D2 x = {2, 4}; L3 y = {5, 6, 7}; return f(self, x, y, 9) * 10; }
D2 (*g)(void *, double);
int m3(D2 (*f)(void *, double), void *self) { D2 r = f(self, 1.5); return r.a * 100 + r.b; }
int s1(int (*f)(double, I2, float)) { I2 x = {3, 4}; return f(1.5, x, 0.5f); }
