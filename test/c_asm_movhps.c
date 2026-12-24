/* movlps/movhps/movlpd/movhpd, load and store, in inline asm (gcc 14's
   libgcc generic-morestack.c needs movhps) */
#include <stdio.h>
int main(void) {
  double a[2] = {1.5, 2.5}, b[2] = {0, 0};
  float f[4] = {1, 2, 3, 4}, g[4] = {0, 0, 0, 0};
  __asm__ volatile("xorps %%xmm1, %%xmm1\n\tmovlpd %1, %%xmm1\n\tmovhpd %2, %%xmm1\n\t"
                   "movhpd %%xmm1, %0" : "=m"(b[0]) : "m"(a[1]), "m"(a[0]) : "xmm1");
  __asm__ volatile("movlpd %1, %%xmm2\n\tmovlpd %%xmm2, %0" : "=m"(b[1]) : "m"(a[1]) : "xmm2");
  __asm__ volatile("xorps %%xmm3, %%xmm3\n\tmovlps %3, %%xmm3\n\tmovhps %2, %%xmm3\n\t"
                   "movhps %%xmm3, %0\n\tmovlps %%xmm3, %1"
                   : "=m"(*(double *)&g[0]), "=m"(*(double *)&g[2])
                   : "m"(*(double *)&f[0]), "m"(*(double *)&f[2]) : "xmm3");
  printf("%g %g %g %g %g %g\n", b[0], b[1], g[0], g[1], g[2], g[3]);
  return 0;
}
