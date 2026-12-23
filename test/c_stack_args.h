/* arguments on the stack: 32 and 64-byte vectors and aligned structs at a
   multiple of their alignment, and named structs before a variadic tail.
   c_stack_args_one.c is the whole program without __int128, for the other
   targets. bug-c-stack-arguments-aligned-above-16-and-structs-before-a-variadic-tail */
#include <stdio.h>
#include <stdarg.h>
typedef int v8 __attribute__((vector_size(32)));
typedef double d4 __attribute__((vector_size(32)));
typedef int v16 __attribute__((vector_size(64)));
struct s1 { v8 v; }; struct s2 { int k; v8 v; };
int f1(v8 a); int f2(int k, v8 a, int j, v8 b); int f3(int a,int b,int c,int d,int e,int f,int g, v8 v, int h);
double f4(double x, d4 a, int j); v8 f5(v8 a, int k); struct s1 f6(struct s1 a, int k); int f7(int g, struct s2 a, int k);
int f8(int n, ...); int f9(int k, v16 a, int j); v16 f10(v16 a, int k);
struct __attribute__((aligned(64))) s3 { int k[20]; };
struct big { long l[5]; };
int f11(int a,int b,int c,int d,int e,int f,int g, struct s3 s, int h, v8 v, int i);
int f12(v8 a, int n, ...); int f13(struct big b, int n, ...); int f14(int a,int b,int c,int d,int e,int f,int g, v8 v, ...);
int f15(int (*fp)(int,int,int,int,int,int,int,v8,int), v8 v);
int f16(int n, ...);
struct dd { double x, y; }; struct ll { long a, b; }; struct ld { long a; double b; }; struct c3 { char c[3]; };
long f17(struct dd p, struct ld q, int n, ...); long f18(struct ll a, struct ll b, int c, struct ll d, int n, ...);
struct big f19(struct c3 c, long double x, __int128 i, int n, ...); double f20(double a, float b, struct dd c, struct dd d, struct dd e, double f, struct dd g, int n, ...);
