/* shrdq/shldq/shrdl with the count in %cl and a size suffix (gcc 14's
   libgcc soft-fp: shrdq %%cl,%1,%0) */
#include <stdio.h>
int main(void) {
  unsigned long long lo = 0x0123456789abcdefULL, hi = 0xfedcba9876543210ULL, l2 = lo;
  unsigned int a = 0x12345678u, b = 0x9abcdef0u;
  unsigned char n = 12;
  __asm__("shrdq %%cl, %1, %0" : "+r"(lo) : "r"(hi), "c"(n));
  __asm__("shldq %%cl, %1, %0" : "+r"(l2) : "r"(hi), "c"(n));
  __asm__("shrdl %%cl, %1, %0" : "+r"(a) : "r"(b), "c"(n));
  printf("%016llx %016llx %08x\n", lo, l2, a);
  return 0;
}
