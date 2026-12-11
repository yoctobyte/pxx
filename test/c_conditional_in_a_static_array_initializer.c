/* A conditional, comparison or logical operator in a static array
   initializer: the flat-integer path's token allowlist had none of ? : == !=
   < <= > >= && || !, so such a list fell to the path that keeps no values and
   the table read 0. gcc builds gimple_rhs_class_table from DEFTREECODE as
   nested ?: casts, so pxx-built cc1 classed every tree code as invalid and
   failed every input. Lengths first (a dropped list is also mis-sized). */
#include <stdio.h>
enum code { C_A, C_B, C_C, C_D };
#define CLASS(SYM) ((unsigned char) ((SYM) == C_A ? 3 : ((SYM) == C_B || (SYM) == C_C) ? 2 : 1))
static const unsigned char table[] = { CLASS (C_A), CLASS (C_B), CLASS (C_C), CLASS (C_D) };
static int mixed[] = { 1 ? 4 : 5, 2 < 3, 7 >= 9, !0, 1 && 0, 0 || 6, 5 != 5 };
int main (void)
{
  printf ("COND STATIC %d %d", (int) (sizeof table / sizeof table[0]), (int) (sizeof mixed / sizeof mixed[0]));
  printf (" %d %d %d %d", table[0], table[1], table[2], table[3]);
  printf (" %d %d %d %d %d %d %d\n", mixed[0], mixed[1], mixed[2], mixed[3], mixed[4], mixed[5], mixed[6]);
  return 0;
}
