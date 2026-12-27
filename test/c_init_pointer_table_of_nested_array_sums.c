/* A table of pointers into a global array by nested sums, Linux's
   x86_nops[] = { NULL, x86nops, x86nops + 1, x86nops + 1 + 2, .. }
   (arch/x86/kernel/alternative.c). The flat pre-scan stopped at the `+`
   ("expected }"); a --freestanding bake took only one step. The row
   runs it against gcc and reads the freestanding addends. */
#include <stdio.h>
static const unsigned char nops[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
static const short wide[] = { 10, 20, 30, 40, 50 };
const unsigned char * const tab[] = { NULL, nops, nops + 1, nops + 1 + 2, nops + 1 + 2 + 3 };
const short *w = wide + 1 + 2;
int main(void) { printf("%d %d %d %d\n", *tab[2], *tab[3], *tab[4], *w); return 0; }
