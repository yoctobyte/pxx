/* aligned(N) above 16 on any local: scalars, structs, initialized and 2-D
   arrays. The function gets an entry stub that aligns the stack, so rbp is a
   multiple of N. Functions with parameters on the stack keep the ABI frame.
   feature-c-an-over-aligned-local-is-not-aligned */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <setjmp.h>
#define A(n) __attribute__((aligned(n)))
#define M(p, n) ((int) ((uintptr_t) (p) % (n)))
typedef int al_t A(32);
struct V { double d[4]; } A(32);
typedef struct { char c; int x A(64); } W;
struct R { long a, b, c; };
static int bad;
static void chk (const void *p, int n) { if (M (p, n)) bad++; }
static int scalar (int a, int b) {
  char pad = 1; int l A(32) = a; al_t m = b; long q A(128);
  chk (&l, 32); chk (&m, 32); chk (&q, 128);
  q = l + m; l++; int *p = &l; *p += 2;
  return (int) q + l + pad + (int) sizeof l;
}
static double strct (double x, struct V *in) {
  struct V v = { { x, 2, 3, 4 } }; W w = { 'c', 7 };
  chk (&v, 32); chk (&w, 64); chk (&w.x, 64);
  v.d[1] += in->d[0]; w.x++;
  return v.d[0] + v.d[1] + w.x + sizeof v + sizeof w;
}
static int arr (int n) {
  int a[4] A(64) = { 1, 2, 3 }; char m[2][5] A(32) = { "ab", "cd" };
  chk (a, 64); chk (m, 32);
  if (n > 0) return a[n % 4] + m[1][1] + arr (n - 1);
  return a[0] + (int) sizeof a + (int) sizeof m + (int) sizeof m[0];
}
static struct R sret (int k, struct R *r, float f) {
  int t A(64) = k; struct R o = { t, r->b, (long) f };
  chk (&t, 64); o.c += t; return o;
}
static int va (int n) {
  char g A(64) = 5; char v[n]; char *q = __builtin_alloca (n);
  memset (v, 1, n); memset (q, 2, n); chk (&g, 64);
  return g + v[n - 1] + q[0];
}
static int seven (int a, int b, int c, int d, int e, int f, int g, double h) {
  int z[3] A(64); chk (z, 64); z[1] = g; return a + b + c + d + e + f + z[1] + (int) h;
}
/* parameters on the stack: no entry stub; an initialized array keeps its
   values (its stores went through a pointer slot for a few hours) */
static int eight (int a, int b, int c, int d, int e, int f, int g, int n) {
  int i[4] A(64) = { 1, 2, 3 }; char s[] A(32) = "wxyz"; int z[3] A(64);
  chk (z, 64); z[2] = 9; return a + b + c + d + e + f + g + i[n] * 100 + i[3] + s[n] + z[2] + (int) sizeof s;
}
static int jmp (int k) {
  jmp_buf b; volatile int g A(64) = k; chk ((const void *) &g, 64);
  if (setjmp (b) == 0) { g = g + 1; longjmp (b, 1); }
  return g;
}
int main (int argc, char **argv) {
  int top A(64) = argc; struct V in = { { 10 } }; struct R r = { 1, 2, 3 };
  int (*fp) (int, int) = scalar;
  chk (&top, 64); chk (&in, 32);
  for (int i = 0; i < 3; i++) { int in_loop A(32) = i; chk (&in_loop, 32); top += in_loop + fp (i, 2); }
  r = sret (4, &r, 2.5f);
  printf ("%d %g %d %ld %ld %ld %d %d %d\n", top, strct (1.5, &in), arr (5), r.a, r.b, r.c,
          va (9), seven (1, 2, 3, 4, 5, 6, 7, 8.5), jmp (3) + eight (1, 2, 3, 4, 5, 6, 7, 2));
  printf ("%s misaligned %d\n", argv[0] ? "ok" : "", bad);
  return 0;
}
