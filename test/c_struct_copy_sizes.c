/* copies of every small size: assignment, argument, return, through pointers,
   and nothing outside the object written */
#include <stdio.h>
#include <string.h>
#define EACH(X) X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(15) X(16) X(17) \
  X(20) X(23) X(24) X(31) X(32) X(33) X(39) X(40) X(47) X(48) X(55) X(56) X(63) X(64) X(65) X(71) X(72) X(128) X(200)
#define T(n) \
struct s##n { unsigned char b[n]; }; \
struct g##n { unsigned char lo[8]; struct s##n s; unsigned char hi[8]; }; \
static struct s##n ret##n (struct s##n a) { a.b[0] ^= 1; a.b[n - 1] += 3; return a; } \
static void run##n (void) \
{ \
  struct g##n x, y; struct s##n *p = &y.s, z; int i, bad = 0; unsigned h = 0; \
  memset (&x, 0xaa, sizeof x); memset (&y, 0x55, sizeof y); \
  for (i = 0; i < n; i++) x.s.b[i] = i * 7 + n; \
  y.s = x.s; z = *p; *p = ret##n (z); y.s = *p; \
  for (i = 0; i < 8; i++) bad += y.lo[i] != 0x55 || y.hi[i] != 0x55 || x.lo[i] != 0xaa || x.hi[i] != 0xaa; \
  bad += memcmp (&z, &x.s, n) != 0; \
  for (i = 0; i < n; i++) h = h * 31 + y.s.b[i]; \
  printf ("%d %u %d\n", n, h, bad); \
}
EACH (T)
#define R(n) run##n ();
int main (void) { EACH (R) return 0; }
