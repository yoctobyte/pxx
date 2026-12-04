/* A pointer to an array of UNKNOWN size, `T (*p)[]`: `*p` is the array (it
   decays to a T* at the same address) and `(*p)[i]` is element i. pxx
   recorded it as a plain `T *`, so `*p` was one T. A char-array parameter
   crashed in printf, `(*gp)[2]` read through tbl[0], and systemd's
   unlink_tempfilep `endswith(*p, ...)` (const_generic) matched no
   association. */
#include <stdio.h>
#include <string.h>
#define K(x) _Generic((x), char *: "char*", char: "char", int *: "int*", void *: "void*", default: "other")
#define const_generic(ptr, call) _Generic(0 ? (ptr) : (void *) 1, const void *: (const typeof(*call) *) (call), void *: (call))
#define endswith(s, suf) const_generic((s), xendswith(s, suf))
static char *xendswith(const char *s, const char *suf) {
  size_t a = strlen(s), b = strlen(suf);
  return a >= b && !strcmp(s + a - b, suf) ? (char *)s + a - b : NULL;
}
static void f(char (*p)[]) {
  char *s = *p, *e = endswith(*p, ".XXXXXX");
  printf("%s %c %zu %s %d %s\n", *p, (*p)[1], strlen(*p), s + 1, (int)sizeof(**p), e ? e : "-");
  printf("%s %s %s\n", K(*p), K(0 ? (*p) : (void *)1), K((*p)[0]));
}
static int sum(int (*a)[], int n) { int t = 0; for (int i = 0; i < n; i++) t += (*a)[i]; return t; }
struct holder { int n; int (*row)[]; };
int tbl[3] = {5, 6, 7};
int (*gp)[] = &tbl;
int main(void) {
  char b[] = "/tmp/fooXXXX.XXXXXX";
  f(&b);
  int v[3] = {1, 2, 3};
  int (*lp)[] = &v;
  struct holder h = { 3, &tbl };
  (*lp)[1] = 20;
  (*h.row)[0] = 50;
  printf("%d %d %d %d %d\n", sum(&v, 3), sum(gp, 3), (*gp)[2], (*lp)[1], (*h.row)[0]);
  printf("%s %d\n", K(*gp), (int)((char *)&(*gp)[2] - (char *)*gp));
  return 0;
}
