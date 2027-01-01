/* bug-c-pointer-to-array-shapes-that-are-still-lost */
#include <stdio.h>
typedef int rowp[5];
typedef int (*rp)[5];
struct M { int (**c)[5]; rp *d; rowp **e; int (*one)[5]; };
typedef int (*rpt)[5]; struct A { rpt arr[3]; short **sf[2][2]; };
int main(void) { setvbuf(stdout, 0, _IONBF, 0);
  int a[5] = {1, 2, 3, 4, 5}, b[2][5] = {{1, 2, 3, 4, 5}, {6, 7, 8, 9, 10}};
  typeof(&a) p = &a; printf("1 %d %d\n", (int)sizeof *p, (*p)[1]);
  typeof(&b[0]) p2 = b; printf("2 %d %d %d\n", (int)sizeof *p2, p2[1][1], (*(p2 + 1))[2]);
  int (*pa)[5] = b; typeof(&pa) pp = &pa; printf("3 %d %d %d\n", (int)sizeof **pp, (**pp)[1], (*pp)[1][2]);
  typeof(pa) pq = b; printf("4 %d %d\n", (int)sizeof *pq, pq[1][3]);
  struct M m = {&pa, &pa, &pa, b}; printf("5 %d %d %d %d\n", (int)sizeof **m.c, (**m.c)[2], (*m.c)[1][2], (int)sizeof *m.one);
  printf("6 %d %d %d\n", (int)sizeof **m.d, (**m.d)[2], (*m.d)[1][2]);
  printf("7 %d %d %d\n", (int)sizeof **m.e, (**m.e)[2], (*m.e)[1][2]);
  int n = 5, x[3][5] = {{1, 2, 3, 4, 5}, {6, 7, 8, 9, 10}}, (*v)[n] = x, (*w)[n] = v; printf("8 %d %d %d\n", (int)sizeof *w, w[1][1], (int)sizeof *v);
  short s1 = -7, *s2 = &s1, **s3 = &s2; short **sf[2][2] = {{s3, s3}, {s3, s3}}; printf("9 %d %d %d\n", ****sf, **sf[1][1], (int)sizeof ****sf);
  short **(*q)[2] = sf; printf("10 %d %d\n", **q[1][0], (int)sizeof **q[1][0]);
  struct A z; z.arr[1] = b; z.sf[1][1] = s3; printf("11 %d %d %d\n", (int)sizeof *z.arr[1], z.arr[1][1][1], **z.sf[1][1]);
  int (**dd)[5] = &pa; printf("12 %d %d %d\n", (int)sizeof **dd, (**dd)[2], (*dd)[1][2]);
  struct M *mp = &m; printf("13 %d %d\n", (int)sizeof **mp->c, (*mp->c)[1][4]);
  void *vv = b; printf("15 %d\n", (int)sizeof ((int (*)[5])vv)[1]); printf("16 %d %d\n", (int)(m.one + 1 - b), (int)((char *)(m.c + 1) - (char *)m.c)); printf("17 %d\n", (int)((char *)(*m.c + 1) - (char *)*m.c));
  return 0; }
