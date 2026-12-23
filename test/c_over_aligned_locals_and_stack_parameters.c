/* aligned(N) above 16 in functions that read their caller's frame: parameters
   on the stack, a variadic tail, __builtin_return_address. */
#include <stdio.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#define A(n) __attribute__((aligned(n)))
static int bad;
static void chk (const void *p, int n) { if ((uintptr_t) p % n) bad++; }
struct big { long a[5]; };
struct pair { int x; double y; };
struct wide { long d[4]; } A(32);
static int ten (int a, short b, char c, long d, int e, int f, signed char g, short h, long i, int j) {
  int z A(64) = g; struct { int q A(32); } w = { h }; int arr[3] A(128) = { 1, 2, 3 };
  chk (&z, 64); chk (&w, 32); chk (arr, 128);
  g++; i += 2;
  return a + b + c + d + e + f + g * 10 + h * 100 + i * 1000 + j * 10000 + z + w.q + arr[2];
}
static double floats (double a, float b, double c, float d, double e, float f, double g, float h, float i, double j, int k) {
  double z A(32) = i; chk (&z, 32); return a + b + c + d + e + f + g + h + z * 10 + j * 100 + k;
}
static long structs (int n, struct big b, struct pair p, long double l, struct big *q, struct wide w) {
  char z[7] A(64) = "abcdef"; chk (z, 64); b.a[4]++;
  return n + b.a[0] + b.a[4] + p.x + (long) p.y + (long) l + q->a[1] + z[2] + w.d[3];
}
static struct big ret (struct big b, int c, ...) {
  int z A(64) = c; va_list ap; chk (&z, 64);
  va_start (ap, c); while (z--) b.a[z % 5] += va_arg (ap, int); va_end (ap); return b;
}
static double va (const char *f, ...) {
  double s A(64) = 0; va_list ap, a2; chk (&s, 64); va_start (ap, f); va_copy (a2, ap);
  for (; *f; f++)
    if (*f == 'd') s += va_arg (ap, int); else if (*f == 'f') s += va_arg (ap, double);
    else if (*f == 'l') s += va_arg (ap, long); else if (*f == 'L') s += va_arg (ap, long double);
    else { struct big b = va_arg (ap, struct big); s += b.a[3]; }
  va_end (ap); s += va_arg (a2, int); va_end (a2); return s;
}
static int va9 (int a, int b, int c, int d, int e, int f, int g, int h, const char *fmt, ...) {
  char buf[64] A(32); va_list ap; chk (buf, 32);
  va_start (ap, fmt); vsnprintf (buf, sizeof buf, fmt, ap); va_end (ap); puts (buf); return a + g * h + b + c + d + e + f;
}
__attribute__((noinline)) static void *plain (void) { return __builtin_return_address (0); }
__attribute__((noinline)) static void *aligned (void) { int z A(64) = 1; chk (&z, 64); return __builtin_return_address (0); }
static int rec (int n, int a, int b, int c, int d, int e, int f, int g) {
  int z A(256) = g; chk (&z, 256); return n ? rec (n - 1, b, c, d, e, f, g, a) + z : z;
}
int main (void) {
  struct big b = { { 1, 2, 3, 4, 5 } }, r; struct pair p = { 6, 7.5 }; struct wide w = { { 1, 2, 3, 40 } };
  int (*fp) (int, short, char, long, int, int, signed char, short, long, int) = ten;
  printf ("%d %d\n", ten (1, 2, 3, 4, 5, 6, 7, 8, 9, 10), fp (1, 2, 3, 4, 5, 6, -7, -8, -9, -10));
  printf ("%g\n", floats (1, 2, 3, 4, 5, 6, 7, 8, 9.5f, 10.25, 11));
  printf ("%ld\n", structs (1, b, p, 9.75L, &b, w));
  r = ret (b, 9, 1, 2, 3, 4, 5, 6, 7, 8, 9);
  printf ("%ld %ld %ld %ld %ld\n", r.a[0], r.a[1], r.a[2], r.a[3], r.a[4]);
  printf ("%g\n", va ("dflddddddfffffffffLbd", 1, 2.5, 3L, 4, 5, 6, 7, 8, 9, 1., 2., 3., 4., 5., 6., 7., 8., 9., 10.5L, b, 12));
  printf ("%d\n", va9 (1, 2, 3, 4, 5, 6, 7, 8, "%d %s %g %ld %d", 11, "x", 2.5, 12L, 13));
  char *q1 = plain (), *q2 = aligned ();
  printf ("%d %d\n", q2 > q1 && q2 - q1 < 200 && q1 > (char *) main, rec (9, 1, 2, 3, 4, 5, 6, 7));
  printf ("misaligned %d\n", bad);
  return 0;
}
