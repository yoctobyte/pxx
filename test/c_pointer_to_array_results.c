/* bug-c-pointer-to-array-shapes-that-are-still-lost */
#include <stdio.h>
typedef int rowp[5]; typedef int (*rp)[5];
int b[2][5] = {{1, 2, 3, 4, 5}, {6, 7, 8, 9, 10}}; int (*pa)[5] = b;
int (**g1)[5] = &pa; rp *g2 = &pa; rowp **g3 = &pa;
#define T(n, e) printf(n " %d %d %d %d\n", (int)sizeof **e, (**e)[2], (*e)[1][2], (int)((char *)(*e + 1) - (char *)*e))
void f(int (**p1)[5], rp *p2, rowp **p3) { T("p1", p1); T("p2", p2); T("p3", p3); }
int (**r1(void))[5] { return &pa; } rp *r2(void) { return &pa; } rowp **r3(void) { return &pa; }
int main(void) { setvbuf(stdout, 0, _IONBF, 0);
  int (**l1)[5] = &pa; rp *l2 = &pa; rowp **l3 = &pa; static int (**s1)[5] = &pa; static rp *s2 = &pa; static rowp **s3 = &pa;
  T("l1", l1); T("l2", l2); T("l3", l3);
  T("s1", s1); T("s2", s2); T("s3", s3);
  T("g1", g1); T("g2", g2); T("g3", g3); f(&pa, &pa, &pa);
  int (**cc1)[5] = &pa, (**cc2)[5] = &pa; T("cc", cc2);
  T("r1", r1()); T("r2", r2()); T("r3", r3());
  T("c1", ((int (**)[5])g1)); T("c2", ((rp *)g1)); T("c3", ((rowp **)g1)); T("ad", (&pa));
  return 0; }
