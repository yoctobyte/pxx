/* `void (*f[2])(int *)` as a parameter took its element size from the int *,
   the last parameter in the list: f[1] called half an address, f++ moved one byte.
   bug-c-an-array-of-function-pointers-parameter-crashes */
#include <stdio.h>
#include <string.h>
typedef int (*FT)(int); typedef void (*VT)(int *); typedef VT VA[2]; typedef int (*CT)(const char *, const char *);
struct R { int a, b, c; };
static int A(int a) { return a + 1; } static int B(int a) { return a * 10; } static void X(int *r) { *r = 1; } static void Y(int *r) { *r = 9; }
static double D1(double a) { return a / 2; } static double D2(double a) { return a * 2; } static int S1(struct R *r) { return r->a; } static int S2(struct R *r) { return r->c; }
static struct R V1(char c, struct R r) { r.a += c; return r; } static struct R V2(char c, struct R r) { r.b += c; return r; }
static char *C1(char *s) { return s; } static char *C2(char *s) { return s + 1; }
static int f1(void (*f[2])(int *), int i) { int r = 0; f[i](&r); return r; }
static int f2(int (*f[])(int), int i) { f++; return (*f)(i) + f[-1](i); }
static int f3(int (*f[3])(const char *, const char *), int i) { return f[i]("b", "a") > 0; }
static double f4(double (*f[2])(double), double v) { return f[1](v) + (*f)(v) + (*(f + 1))(v); }
static int f5(int (*f[2])(struct R *), struct R *r) { return f[0](r) * 100 + (*f[1])(r); }
static struct R f6(struct R (*f[2])(char, struct R), struct R r) { return f[1](3, f[0](2, r)); }
static char *f7(char *(*f[2])(char *), char *s) { return f[1](f[1](f[0](s))); }
static int f8(void (*f[][2])(int *), int i) { int r = 0, q = 0; f[1][i](&r); (*f[0][i])(&q); return r * 10 + q; }
static int f9(VA f, int i) { int r = 0; f[i](&r); f++; (*f)(&i); return r * 10 + i; }
static int g1(VT f[2], int i) { int r = 0; f[i](&r); return r; }
static int g2(void (**f)(int *), int i) { int r = 0; f[i](&r); return r; }
static int g3(int n, void (*f[])(int *)) { int r = 0, s = 0; void (**e)(int *) = f + n; while (f < e) { (*f++)(&r); s = s * 10 + r; } return s; }
static int g4(int (*const f[])(int, char *, short *), int n) { short s = 5; return f[n](2, "q", &s); } static int Z(int a, char *b, short *c) { return a + *b + *c; }
static int g5(void (*f[2])(int *), void (*g[2])(int *), int *z) { f[1](z); g[0](z + 1); return f[0] == g[0] ? (int)(&f[1] - f) : -1; }
static int h1(VT f[][2], int i) { int r = 0, q = 0; f[1][i](&r); (*f[0][i])(&q); return r * 10 + q; }
static int h2(int (*f[][2][3])(char *), int i, int j, int k) { f++; return f[-1][i][j]("abc") * 10 + (*f[0][i][k])("xyz") + (int)(sizeof *f / sizeof ***f); }
static int P1(char *s) { return s[0] - 'a'; } static int P2(char *s) { return s[1] - 'a'; } static int P3(char *s) { return s[2] - 'a'; }
struct M { void (*h[2])(int *); int k; }; static int g6(struct M *m) { return f1(m->h, m->k); }
static int g7(void (*f[2])(short *, long long *), short *s) { long long l = 0; f[1](s, &l); return *s + (int)l; } static void Q(short *s, long long *l) { *s = 3; *l = 40; }
static int (*c[2][2][3])(char *) = { { { P1, P2, P3 }, { P3, P1, P2 } }, { { P2, P2, P1 }, { P1, P3, P3 } } };
int main(void) { VT v[2] = { X, Y }; FT u[2] = { A, B }; VT w[2][2] = { { X, Y }, { Y, X } }; struct R r = { 1, 2, 3 }; int z[2] = { 0, 0 }; struct M m = { { X, Y }, 1 }; short s = 0;
 printf("%d %d %d %d %d %g %d\n", f1(v, 0), f1(v, 1), f2(u, 4), f3((CT[]){ strcmp, strcmp, strcoll }, 1), f3((int (*[3])(const char *, const char *)){ strcmp, strcoll, strcmp }, 2), f4((double (*[2])(double)){ D1, D2 }, 3), f5((int (*[])(struct R *)){ S1, S2 }, &r));
 r = f6((struct R (*[2])(char, struct R)){ V1, V2 }, r); printf("%d %d %d %s %d %d %d %d\n", r.a, r.b, r.c, f7((char *(*[2])(char *)){ C1, C2 }, "hello"), f8(w, 0), f8(w, 1), f9(v, 1), f9(v, 0));
 printf("%d %d %d %d", g1(v, 1), g2(v, 1), g3(2, v), g4((int (*[])(int, char *, short *)){ 0, Z }, 1)); printf(" %d", g5(v, v, z)); printf(" %d %d %d", z[0], z[1], g6(&m)); printf(" %d\n", g7((void (*[2])(short *, long long *)){ 0, Q }, &s)); {  printf("%d %d %d %d\n", h1(w, 0), h1(w, 1), h2(c, 0, 2, 1), h2(c, 1, 0, 2)); } return 0; }
