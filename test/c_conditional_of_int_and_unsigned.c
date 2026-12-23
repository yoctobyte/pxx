/* ?: converts its arms to the common type (C11 6.5.15p5). */
#include <stdio.h>
enum { E1 = -4 };
int main (void)
{
  int c = 1, m = -4; unsigned u = 5; long l = -7; short s = -3; unsigned char uc = 9;
  printf ("%d %d %d %d\n", 33 < (1 ? E1 : 5u), 33 < (c ? m : u), 33 < (c ? -4 : 5u), 33 < (0 ? 5u : -4));
  printf ("%g %g %g %g\n", (double) (c ? m : u), (double) (1 ? -4 : 5u), 1.0 * (1 ? 4294967295u : 3), 1.0 * (c ? s : uc));
  printf ("%ld %ld %ld %d\n", (long) (c ? m : u), (long) (1 ? m : 5u), (long) (1 ? -1 : 0u), (int) sizeof (1 ? 'a' : 0L));
  printf ("%d %d %d\n", (1 ? -1 : 0ul) > 5, (c ? l : u) > 5, (c ? -1 : sizeof 1) > 5);
  printf ("%ld %lu %d\n", (1 ? -1 : 2u) / 2L, (1 ? -8 : 2u) / 2ul, (1 ? -8 : 2u) / 2 == 2147483644);
  if ((1 ? -1 : 0u) > 0) puts ("big"); if ((u ? m : u) >> 28 == 15) puts ("logical");
  return 0;
}
