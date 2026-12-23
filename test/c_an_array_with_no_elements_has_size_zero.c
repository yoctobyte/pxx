/* An array declared with no elements has none: sizeof is 0 and a loop over
   ARRAY_SIZE runs no times (busybox volume_id_probe_all called the NULL
   entry of an empty probe list). File scope, a function-pointer table, a
   local static, a declared [0], and a non-empty control.
   bug-c-an-array-with-an-empty-initializer-or-zero-length-has-one-element */
#include <stdio.h>
typedef int (*fp)(void);
static const fp none[] = { };
int a[] = { };
int z[0];
static int one (void) { return 1; }
static const fp some[] = { one };
int main (void) {
  static const int loc[] = { };
  printf ("%d %d %d %d %d %d\n", (int)(sizeof none / sizeof none[0]), (int) sizeof a, (int) sizeof z, (int) sizeof loc, (int)(sizeof some / sizeof some[0]), (int)(&a[0] != 0));
  return 0;
}
