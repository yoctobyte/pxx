/* A GNU range designator whose bounds are expressions, not bare literals.
   gnulib regex has `utf8_sb_map = { [0 ... 0x80 / BITSET_WORD_BITS - 1] =
   BITSET_WORD_MAX }`; pxx's element counter bailed on the expression and the
   table came out all 0, so no bracket expression (`[a-z]`) ever matched in
   GRUB's `regexp`. */
#include <stdio.h>
#define W 64
static const unsigned long a[4] = { [0 ... 0x80 / W - 1] = ~0UL };
static const unsigned long c[4] = { [1 ... (2 + 1)] = 9 };
static const int d[] = { [1 ... 2 * 2] = 5, 6 };
int main(void)
{
  printf("%lx %lx %lx | %lx %lx %lx | %zu %d %d %d\n", a[0] & 0xff, a[1] & 0xff, a[2],
         c[0], c[1], c[3], sizeof d / sizeof d[0], d[0], d[4], d[5]);
  return 0;
}
