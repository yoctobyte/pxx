/* many features in one program */
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <stdarg.h>
/* designated initialisers, compound literals, flexible members, bitfields, unions, _Generic, va_copy, VLAs, function pointers, statement exprs, labels as values */
struct bf { unsigned a:3; int b:5; unsigned :0; unsigned c:12; long long d:40; _Bool e:1; }; struct fl { int n; short v[]; }; static struct fl sf = { 3, { 1, 2, 3 } };
enum { X = 5, Y = X * 2, Z }; typedef struct { int k; union { int i; float f; char s[8]; }; struct { short p, q; } in[2]; } T;
static const T tab[] = { [2] = { 1, { .s = "abc" }, { { 1, 2 }, { .q = 4 } } }, [0].k = 9, [1] = { .f = 1.5f, .in[1].p = 7 } };
#define TN(x) _Generic((x), int: "int", unsigned: "uint", char *: "charp", const char *: "ccharp", double: "double", float: "float", default: "other", long: "long", unsigned char: "uc")
static int vs(int n, ...) { va_list a, b; int s = 0; va_start(a, n); va_copy(b, a); for (int i = 0; i < n; i++) s += va_arg(a, int); for (int i = 0; i < n; i++) s = s * 2 + va_arg(b, int); va_end(a); va_end(b); return s; }
static int vl(int n, int m, int a[n][m]) { int s = 0; for (int i = 0; i < n; i++) for (int j = 0; j < m; j++) s += a[i][j] * (i + 1); return s + (int)sizeof a[0]; }
static int go(int op, int v) { static void *l[] = { &&add, &&sub, &&end }; goto *l[op]; add: v += 10; goto end; sub: v -= 10; end: return v; }
typedef int (*fp)(int); static int inc(int x) { return x + 1; } static int dbl(int x) { return x * 2; } static fp pick(int i) { fp t[] = { inc, dbl }; return t[i]; } static int (*(*pp)(int))(int) = pick;
struct big { int a[10]; char c; }; static struct big mk(int n) { return (struct big){ .a = { [3] = n, n + 1 }, .c = 'x' }; }
int main(void) {
  struct bf b = { 9, -3, 4000, -5, 7 }; printf("%d %d %d %lld %d %zu\n", b.a, b.b, b.c, (long long)b.d, b.e, sizeof b); b.a += 5; b.b <<= 2; b.d++; printf("%d %d %lld\n", b.a, b.b, (long long)b.d);
  printf("%d %d %zu %zu\n", sf.v[2], Z, sizeof sf, offsetof(T, in[1].q)); for (int i = 0; i < 3; i++) printf("%d %d %d %d;", tab[i].k, tab[i].i, tab[i].in[0].q, tab[i].in[1].p + tab[i].in[1].q); puts(tab[2].s);
  char c = 1; printf("%s %s %s %s %s %s\n", TN(1), TN(c + 1u), TN("a"), TN(1.0f), TN((unsigned char)1), TN(1L)); printf("%d %d\n", vs(3, 1, 2, 3), vs(0)); int n = 2, a[2][3] = { { 1, 2, 3 }, { 4, 5 } }; printf("%d\n", vl(n, 3, a)); int v[n * 3]; memset(v, 0, sizeof v); v[5] = 4; printf("%zu %d\n", sizeof v, v[5]);
  printf("%d %d %d\n", go(0, 5), go(1, 5), go(2, 5)); printf("%d %d\n", pick(1)(7), pp(0)(7)); printf("%d %d %c\n", mk(6).a[3], mk(6).a[4], mk(1).c); printf("%d\n", ({ int q = 3; q * q; }) + (n ?: 9)); int *p = (int[]){ 4, 5, 6 }; printf("%d %td\n", p[2], &p[2] - p);
  unsigned char u = 250; u += 10; signed char s = 127; s++; short sh = 40000; printf("%d %d %d %d\n", u, s, sh, (int)(unsigned short)-1); printf("%d %d %d %u\n", -7 / 2, -7 % 3, -7 >> 1, -7u >> 28); printf("%d\n", 1 ? -1 : 0u > 0); printf("%s\n", (1 ? -1 : 0u) > 0 ? "u" : "s"); switch (n) { case 0 ... 3: puts("r"); break; default: puts("d"); } do { if (n == 2) continue; } while (n-- > 0); printf("%d\n", n); printf("%.3f %g %e %a\n", 3.14159, 1e20, 12345.678, 1.0); printf("%5d|%-5d|%05d|%+d|%x|%#o|%*d|%.*s\n", 42, 42, 42, 42, 255, 8, 6, 7, 2, "abcdef"); long long big = 1LL << 40; printf("%lld %llx %hhd %ld\n", big, big, (char)300, -1L); return 0; }
