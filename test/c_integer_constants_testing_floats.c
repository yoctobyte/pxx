/* integer constant expressions that compare or test floating values */
#include <stdio.h>
typedef int I32;
int v0 = 2.0 > 1.0, v1 = 1.5 < 0.5, v2 = 1 && 0.5, v3 = !0.5, v4 = 0.5 ? 3 : 4;
int v5 = (2.5 > 1) + 2, v6 = (int) 2.9 + 1, v7 = 2.5 == 2.5, v8 = 2.0 != 2.0 || 3 > 2;
int v9 = __builtin_inf () > 1.0, v10 = 0.0 || 0, v11 = !0.0;
int t[3] = { 2.0 > 1.0, 7, 0.5 && 1 };
struct s { int a : 3; int b; } q = { 1.5 < 2, 9 };
enum { E = 2.5 > 1.0, F, G = (I32) 3.7 == 3 };
int arr[(2.5 > 1.0) + 2];
int sh = ((2.5 > 1) << 3) | (0.5 < 0.25), nest = (1 << 3) > 7.5;
struct w { unsigned f : (1.5 > 1.0) ? 5 : 3; } w = { 31 };
_Static_assert (1.0 / 3 < 0.5 && sizeof (double) == 8, "float compare");
_Static_assert (3 > 2 == 1.0, "precedence");
double d0 = 0.5 || 0, d1 = 1 == 2.0 < 3;
int m = 0.5 ? 2.5 > 3 ? 1 : 2 : 3;
int main (void)
{
  int k = 2; switch (k) { case (2.5 > 1.0) + 1: k = 40; }
  static int l = 0.1 > 0.01;
  printf ("%d %d %d %d %d %d %d %d %d %d %d %d\n", v0, v1, v2, v3, v4, v5, v6, v7, v8, v9, v10, v11);
  printf ("%d %d %d %d %d %d %d %d %d\n", t[0], t[1], t[2], q.a, q.b, E, F, G, (int) sizeof arr);
  printf ("%d %d %d %g %g %d %d %d\n", sh, nest, w.f, d0, d1, m, k, l);
  return 0;
}
