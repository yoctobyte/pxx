#include <stdio.h>
#include <stdarg.h>
typedef int v4si __attribute__ ((vector_size (16)));
typedef float v4sf __attribute__ ((vector_size (16)));
typedef double v2df __attribute__ ((vector_size (16)));
typedef float v2sf __attribute__ ((vector_size (8)));
typedef int v2si __attribute__ ((vector_size (8)));
typedef int v8si __attribute__ ((vector_size (32)));
struct sv { v4si v; }; struct sm { v2si a; int b; }; struct sf { v2sf a, b; }; struct sd { double d; long l; };
v4si f1 (v4si a, v4si b); v2df f2 (int k, v2df a, double x, v2df b); v2sf f3 (v2sf a, float x); v2si f4 (v2si a, v2si b);
struct sv f5 (struct sv a, int k); struct sm f6 (struct sm a); struct sf f7 (struct sf a);
v4si f8 (v4si a, v4si b, v4si c, v4si d, v4si e, v4si f, v4si g, v4si h, v4si i, int k, v4si j);
int f9 (int n, ...); v4si f10 (v4si (*p) (v4si, v4si), v4si a); v4sf f11 (v4sf a, struct sd s, v4sf b); v8si f12 (v8si *a, int k);
