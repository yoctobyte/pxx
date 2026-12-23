/* gcc folds __builtin_sqrt & co in integer constant expressions. */
#include <stdio.h>
int a = __builtin_fabs (-3.5); int b = 2.9; int c = 2 * __builtin_fabs (-3.5); int d[] = { __builtin_sqrt (17.0), 5 }; long e = __builtin_floor (-2.5) + 1; struct { int x; char y; } s = { __builtin_ceil (3.2), __builtin_sqrt (81.0) };
enum { E = (int) __builtin_sqrt (50.0) }; char arr[(int) __builtin_sqrt (30.0)]; static int st = (int) __builtin_sqrt (17.0) + 1; unsigned char uc = __builtin_round (6.5);
int main (void) { static int l = __builtin_sqrt (26.0); switch (7) { case (int) __builtin_sqrt (50.0): puts ("case"); } printf ("%d %d %d %d %d %ld %d %d %d %d %d %d %d\n", a, b, c, d[0], d[1], e, s.x, s.y, E, (int) sizeof arr, st, uc, l); return 0; }
