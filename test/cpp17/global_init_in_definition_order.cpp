// [basic.start.dynamic]: the dynamic initializers of one file run in
// definition order. pxx ran them in the order its work list reached the
// globals, so a table built from header constants (gcc's
// processor_alias_table from PTA_64BIT & co, constexpr objects of a class
// type) was built before the constants were computed: every CPU had no ISA
// flags and pxx-built cc1 refused x86-64. g++ prints the three lines below.
//   i386 0 0 0 1 / k8 3 8 1 2 / more 7 8 1 3
#include <cstdio>
#include <cstdint>
#include "global_init_in_definition_order.h"
const pta tab[] = {
  {"i386", P0, 0, 1},
  {"k8", P1, PTA_BASE, 2},
  {"more", P1, PTA_MORE, 3},
};
int main ()
{
  for (int i = 0; i < 3; i++)
    std::printf ("%s %llx %llx %d %d\n", tab[i].name, (unsigned long long) tab[i].flags.low,
                 (unsigned long long) tab[i].flags.high, (tab[i].flags & wib (2)) != wib (), tab[i].model);
  return 0;
}
