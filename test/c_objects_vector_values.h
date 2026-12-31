/* GNU vectors by value between separately compiled C objects: alone, two to
   four in a struct, beside other fields, on the stack, variadic, as results;
   and small structs of odd sizes on the stack */
#include <stdarg.h>
#if defined(__clang__) || defined(OTHERSIDE)
extern int printf(const char *, ...);
#else
#include <stdio.h>
#endif
typedef float v4f __attribute__((vector_size(16))); typedef float v2f __attribute__((vector_size(8)));
typedef int v4i __attribute__((vector_size(16))); typedef signed char v8c __attribute__((vector_size(8)));
struct V1 { v4f a; }; struct V2 { v4f a; v4i b; }; struct V4 { v4i a[4]; }; struct W3 { v2f a; v8c b; v2f c; }; struct M { v4f a; int n; }; struct Q { v2f a; double d; };
struct S6 { signed char c[4]; short s; }; struct S7 { signed char c[7]; }; struct S11 { signed char c[11]; };
v4f f1(int a, v4f b, int c, v2f d); v2f f2(v2f a, v8c b); v4i f3(v4i a, double d, v4i b);
struct V1 g1(struct V1 a); struct V2 g2(int k, struct V2 a, struct V2 b); struct V4 g4(struct V4 a, struct V4 b, struct V4 c); struct W3 g3(struct W3 a, float f, struct W3 b);
struct M gm(struct M a, struct M b); struct Q gq(struct Q a, struct Q b);
int many(int k, v4i a, v4i b, v4i c, v4i d, v4i e, v4i f, v4i g, v4i h, int m, v4i i, v2f j, v4i l);
int va(int n, ...); int odd(int a, int b, int c, int d, int e, int f, int g, int h, struct S6 i, struct S7 j, struct S11 k, struct S6 l);
