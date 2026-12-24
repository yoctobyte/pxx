/* aarch64 inline asm: adrp + :lo12: (add and a load), and ldr =sym, on
   globals. feature-aarch64-kernel-mode-codegen */
#include <stdio.h>
int gv = 42;
long gtab[4] = {5, 6, 7, 8};
int main(void) {
  long a, b, c;
  __asm__ volatile("adrp %0, gv\n\tadd %0, %0, :lo12:gv" : "=r"(a));
  __asm__ volatile("adrp %0, gtab\n\tldr %0, [%0, :lo12:gtab]" : "=r"(b));
  __asm__ volatile("ldr %0, =gtab+16\n\tldr %0, [%0]" : "=r"(c));
  printf("%d %ld %ld %d\n", *(int *)a, b, c, a == (long)&gv);
  return 0;
}
