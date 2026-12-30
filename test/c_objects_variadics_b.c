#include "c_objects_variadics.h"
void v1(long long a, _Bool b, unsigned short c, unsigned char d, void *e, ...)
{ va_list ap; va_start(ap, e); int f = va_arg(ap, int); unsigned long long g = va_arg(ap, unsigned long long); unsigned h = va_arg(ap, unsigned); va_end(ap); printf("v1 %lld %d %d %d %d %d %llu %u\n", a, b, c, d, e != 0, f, g, h); }
void v2(double a, unsigned long long b, double c, ...)
{ va_list ap; va_start(ap, c); void *d = va_arg(ap, void *); unsigned long long e = va_arg(ap, unsigned long long); int f = va_arg(ap, int); va_end(ap); printf("v2 %g %llu %g %d %llu %d\n", a, b, c, d != 0, e, f); }
void v3(void *a, short b, unsigned short c, signed char d, _Bool e, ...)
{ va_list ap; va_start(ap, e); long long f = va_arg(ap, long long); int g = va_arg(ap, int); int h = va_arg(ap, int); va_end(ap); printf("v3 %d %d %d %d %d %lld %d %d\n", a != 0, b, c, d, e, f, g, h); }
void v4(int a, long long b, ...)
{ va_list ap; va_start(ap, b); int c = va_arg(ap, int); double d = va_arg(ap, double); int e = va_arg(ap, int); va_end(ap); printf("v4 %d %lld %d %g %d\n", a, b, c, d, e); }
void v5(int n, const char *fmt, ...)
{ va_list ap; va_start(ap, fmt); printf("v5 %d", n); for (; *fmt; fmt++) if (*fmt == 'i') printf(" %d", va_arg(ap, int)); else if (*fmt == 'l') printf(" %lld", va_arg(ap, long long)); else printf(" %g", va_arg(ap, double)); va_end(ap); printf("\n"); }
double v6(float a, double b, int c, float d, double e, long long f, ...)
{ va_list ap; va_start(ap, f); double g = va_arg(ap, double); va_end(ap); return a + b * 10 + c * 100 + d * 1000 + e * 10000 + (int)f * 100000 + g * 1000000; }
void (*pv5)(int, const char *, ...) = v5;
