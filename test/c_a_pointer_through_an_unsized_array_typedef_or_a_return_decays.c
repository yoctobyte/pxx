/* A pointer to an array of unknown bound, spelled through an unsized array
   typedef (local, global, struct field, cast, parameter) or as a function's
   return type: *p is the array, which decays to its address. Each spelling
   but the plain declarator loaded a pointer from the array's first bytes.
   bug-c-a-pointer-through-an-unsized-array-typedef-or-returned-loads-instead-of-decaying */
#include <stdio.h>
typedef char arr_u[];
typedef char arr4[4];
extern char glob[];
char glob[] = "glob";
arr_u *gv = (arr_u *)glob;
arr_u *gv2, *gv3;
struct S { arr_u *f; };
static arr_u *idu(arr_u *t) { return t; }
static char (*idn(char (*t)[]))[] { return t; }
static char (*idk(char (*t)[4]))[4] { return t; }
int main(void) {
  arr_u *v = (arr_u *)glob, *w = &glob;
  arr4 *v4 = (arr4 *)glob;
  struct S s; s.f = &glob; gv2 = &glob; gv3 = &glob;
  char *r[] = { *v, *w, *gv, *gv2, *gv3, *idn(&glob), *idu(&glob), *(arr_u *)glob, *s.f, *idu(v), (char *)*idk(v4), *v4 };
  int i, ok = 0; for (i = 0; i < 12; i++) { ok += r[i] == glob; if (r[i] != glob) printf("bad %d\n", i); }
  printf("%d (*v)[2]=%c %c sz=%zu\n", ok, (*v)[2], (*idn(&glob))[3], sizeof(*v4));
  return 0;
}
