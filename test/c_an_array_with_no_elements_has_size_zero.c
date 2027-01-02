/* An array declared with no elements has none: sizeof is 0 and a loop over
   ARRAY_SIZE runs no times (busybox volume_id_probe_all called the NULL
   entry of an empty probe list). File scope, a function-pointer table, a
   local static, a declared [0], and a non-empty control.

   And a file-scope array of POINTERS with `= { }`: Linux's ehci-hcd has
   `static struct platform_driver * const platform_drivers[] = { ... }` with
   every entry behind a config option, so on x86 it is empty. The pointer
   array pre-scan read the braces away before the empty initializer was seen:
   it kept one NULL element, and ehci_hcd_init registered it (a NULL pointer
   dereference in __platform_driver_register at boot).
   bug-c-an-array-with-an-empty-initializer-or-zero-length-has-one-element */
#include <stdio.h>
typedef int (*fp)(void);
static const fp none[] = { };
int a[] = { };
int z[0];
static int one (void) { return 1; }
static const fp some[] = { one };
struct drv { int id; };
static struct drv * const drivers[] = { };
static void *ptrs[] = { };
static char *names[] = { };
const char * const cnames[] = { };
static struct drv d1 = { 7 };
static struct drv * const one_drv[] = { &d1 };

static int count_ids (struct drv * const *list, int n) {
  int s = 0;
  for (int i = 0; i < n; i++) s += list[i]->id;
  return s;
}

int main (void) {
  static const int loc[] = { };
  printf ("%d %d %d %d %d %d\n", (int)(sizeof none / sizeof none[0]), (int) sizeof a, (int) sizeof z, (int) sizeof loc, (int)(sizeof some / sizeof some[0]), (int)(&a[0] != 0));
  printf ("%d %d %d %d %d\n", (int) sizeof drivers, (int) sizeof ptrs, (int) sizeof names, (int) sizeof cnames,
          (int)(sizeof one_drv / sizeof one_drv[0]));
  printf ("%d %d\n", count_ids (drivers, (int)(sizeof drivers / sizeof drivers[0])),
          count_ids (one_drv, (int)(sizeof one_drv / sizeof one_drv[0])));
  return 0;
}
