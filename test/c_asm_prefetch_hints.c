/* prefetchnta/t0/t1/t2, prefetch and prefetchw assemble and run (they are
   hints: the program's result does not change). gcc 14's libbacktrace,
   compiled by g++ 4.8.5 and assembled by pxx, uses __builtin_prefetch. */
#include <stdio.h>
static int g[64];
int main(void) {
  int *p = &g[8];
  __asm__ volatile ("prefetchnta %0\n\tprefetcht0 %0\n\tprefetcht1 8(%1)\n\tprefetcht2 (%1)\n\tprefetchw %0\n\tprefetch 16(%1)"
                    :: "m"(g[3]), "r"(p));
  g[3] = 41;
  printf("%d\n", g[3] + 1);
  return 0;
}
