/* c_objects_variadics_a.c calls, _b.c defines; tools/c_objects_cross.sh links them */
#include <stdarg.h>
#ifdef __clang__
extern int printf(const char *, ...);
#else
#include <stdio.h>
#endif
void v1(long long a, _Bool b, unsigned short c, unsigned char d, void *e, ...);
void v2(double a, unsigned long long b, double c, ...);
void v3(void *a, short b, unsigned short c, signed char d, _Bool e, ...);
void v4(int a, long long b, ...);
void v5(int n, const char *fmt, ...);
double v6(float a, double b, int c, float d, double e, long long f, ...);
extern void (*pv5)(int, const char *, ...);
