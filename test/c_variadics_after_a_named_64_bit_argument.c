/* the list starts after the padding word a named 64-bit argument may leave */
#include <stdio.h>
#include <stdarg.h>
struct P { int a, b, c; }; struct D { double d; };
int f1(int a, long long b, ...) { va_list ap; va_start(ap, b); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f2(long long b, int a, ...) { va_list ap; va_start(ap, a); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f3(int a, double b, int c, ...) { va_list ap; va_start(ap, c); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f4(int a, long long b, int c, long long d, ...) { va_list ap; va_start(ap, d); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f5(struct P a, long long b, ...) { va_list ap; va_start(ap, b); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f6(int a, ...) { va_list ap; va_start(ap, a); int r = (int)va_arg(ap, long long); r = r * 10 + va_arg(ap, int); r = r * 10 + va_arg(ap, double); r = r * 10 + va_arg(ap, int); struct P p = va_arg(ap, struct P); r = r * 10 + p.b;  r = r * 10 + va_arg(ap, int); struct D d = va_arg(ap, struct D); r = r * 10 + d.d; r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f7(float a, ...) { va_list ap; va_start(ap, a); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f8(int a, int b, int c, int d, int e, int f, int g, ...) { va_list ap; va_start(ap, g); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, long long); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
int f9(int a, int b, int c, int d, int e, long long f, ...) { va_list ap; va_start(ap, f); int r = va_arg(ap, int); r = r * 10 + va_arg(ap, long long); r = r * 10 + va_arg(ap, int); va_end(ap); return r; }
struct P fa(int a, long long b, ...) { va_list ap; va_start(ap, b); struct P r = {a, (int)b, va_arg(ap, int)}; va_end(ap); return r; }
int main(void) { struct P p = {7, 8, 9}; struct D d = {4}; printf("f1 %d\n", f1(1, 2, 3, 4)); printf("f2 %d\n", f2(1, 2, 3, 4)); printf("f3 %d\n", f3(1, 2, 3, 4, 5)); printf("f4 %d\n", f4(1, 2, 3, 4, 5, 6)); printf("f5 %d\n", f5(p, 2, 3, 4)); printf("f6 %d\n", f6(1, 2ll, 3, 4.0, 5, p, 6, d, 7)); printf("f7 %d\n", f7(1, 2, 3)); printf("f8 %d\n", f8(1, 2, 3, 4, 5, 6, 7, 8, 9ll, 1)); printf("f9 %d\n", f9(1, 2, 3, 4, 5, 6, 7, 8ll, 9));
 struct P q = fa(1, 2, 3); printf("fa %d %d %d\n", q.a, q.b, q.c); int (*fp)(int, long long, ...) = f1; printf("fp %d\n", fp(1, 2, 3, 4)); return 0; }
