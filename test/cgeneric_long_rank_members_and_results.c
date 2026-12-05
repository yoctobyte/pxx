/* _Generic on a struct member and a function result of type long / long *
   / long long *, against gcc -std=c11 (native and -m32 give this output).
   TTypeKind cannot tell long from int on ILP32 nor long long from long on
   LP64, so the rank rides beside the member (CFldLongRank) and the result
   (CProcRetLongRank) as SymCLongRank does for a variable. Before, on i386 a
   long member or result matched `int`, and on x86-64 a `long long *` member
   matched `long *`.
   bug-c-generic-selection-loses-an-array-elements-pointer-target-and-its-constness */
#include <stdio.h>
#define K(x) _Generic((x), int *: "int *", long *: "long *", long long *: "llong *", int: "int", long: "long", default: "default")
typedef long *lp_t;
typedef long l_t;
struct S { long *f; long g; long long *h; };
static long *fret(void) { return 0; }
static long lret(void) { return 0; }
int main(void) {
  struct S s = { 0, 0, 0 }; lp_t a = 0; l_t b = 0; struct S *ps = &s;
  printf("field %s %s %s arrow %s\n", K(s.f), K(s.g), K(s.h), K(ps->f));
  printf("ret %s %s\n", K(fret()), K(lret()));
  printf("alias %s %s\n", K(a), K(b));
  return 0; }
