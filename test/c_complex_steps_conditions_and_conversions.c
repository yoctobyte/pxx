/* ++ and compound assignment of a complex lvalue with side effects, conditions, !, and conversions to a real type */
#include <stdio.h>
#include <complex.h>
static int calls; static double complex g[3] = { 1, 2, 3 }; static double complex *at(int i) { calls++; return &g[i]; }
struct S { int n; float complex f; double complex d[2]; };
static void pc(double complex d) { printf("%g %g\n", creal(d), cimag(d)); }
int main(void) {
  int i = 0; double complex z[3] = { 1 + 2 * I, 3, 4 }; pc(z[0]++); pc(z[0]); pc(++z[0]); pc(z[0]--); pc(--z[0]);
  z[i++] += 1; printf("%d\n", i); pc(z[0]); pc(z[1]); z[i++] *= I; printf("%d\n", i); pc(z[1]); pc(z[2]); *at(1) += 5; printf("%d\n", calls); pc(g[1]); (*at(2))++; printf("%d\n", calls); pc(g[2]);
  struct S s = { 1, 2 + I, { 3, 4 * I } }, *p = &s; p->f++; p->d[1]--; p->f *= 2; p->d[0] -= p->f; pc(s.f); pc(s.d[0]); pc(s.d[1]); double complex *q = z; pc(*q++); pc(*q); pc((*q)++); pc(*q);
  pc(i ? z[0] : 1); pc(i > 5 ? z[0] : 1); pc(i > 5 ? 2.5f : z[0]); float complex f = 0.1f; f++; pc(f); pc(z[0] == z[0]); if (*(z + 1)) puts("nz"); *(z + (i -= 1)) *= 1; printf("%d\n", i); pc(i ? f : z[0]); pc(i > 9 ? f : 2); pc(!z[0]); if (z[0]) puts("t"); pc(z[0] && 0); pc((z[0], z[1])); pc(-z[0]); pc(+z[0]); pc(~z[0]); pc(z[0] / 2); pc(2 / z[0]); pc(creal(z[0]) + z[1] * 2.0f); __real__ z[0] = 9; __imag__ z[0] += 2; pc(z[0]); printf("%g %zu\n", __real__ z[0], sizeof(__imag__ f));
  double complex sum = 0; for (int k = 0; k < 4; k++) sum += cexp(I * k); printf("%.6f %.6f\n", creal(sum), cimag(sum)); int n = z[0]; double d = z[0]; printf("%d %g %d\n", n, d, (int)z[0]); _Bool b = 0 * I + 0.5; printf("%d\n", b); switch ((int)creal(z[0])) { case 9: puts("nine"); } static const double complex k[2] = { 1 + 1 * I, 2.5 }; pc(k[0] * k[1]);
  return 0; }
