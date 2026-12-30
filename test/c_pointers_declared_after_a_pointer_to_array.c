/* Output as gcc. bug-c-a-pointer-declared-after-a-pointer-to-array-takes-its-row */
#include <stdio.h>
typedef int row5[5]; typedef int (*rowp)[5];
static int ga[5] = { 1, 2, 3, 4, 5 }, gm[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } };
int (*gpa)[5] = &ga, *gpi = ga + 1, gn = 7; int (*gpm)[3], **gpp = &gpi;
rowp gra = &ga, grb = &ga; row5 *gqa = &ga, gqb = { 9, 8 };
int main(void) { int a[5] = { 1, 2, 3, 4, 5 };
  printf("%d %d %d %d\n", *gpi, gpi[2], (int)sizeof *gpi, gn); gpm = gm; printf("%d %d %d\n", gpm[1][2], **gpp, (int)sizeof *gpp);
  printf("%d %d %d %d\n", (*gra)[1], (*grb)[2], (*gqa)[3], gqb[1]); printf("%d %d\n", (int)sizeof *grb, (int)sizeof gqb);
  rowp ra = &a, rb = &a, *rc = &rb; row5 *qa = &a, qb = { 9, 8 }, *qc = &qb; printf("%d %d %d %d %d %d\n", (*ra)[1], (*rb)[2], (**rc)[3], (*qa)[4], qb[1], (*qc)[0]); printf("%d %d\n", (int)sizeof *rb, (int)sizeof *qc);
  int (*pa)[5] = &a, *pi = *pa + 1, **pp = &pi, n = 3, (*pb)[5] = pa, (*pc)[3] = gm, *arr[2] = { a, a + 1 }; printf("%d %d %d %d %d %d %d\n", pi[-1], **pp, n, (*pb)[4], pc[1][1], *arr[1], (int)sizeof *pi);
  int *q1 = a, (*q2)[5] = &a, *q3 = a + 3; q3++; printf("%d %d %d\n", *q1, (*q2)[1], *q3); static int (*sa)[5], *si; si = a + 2; sa = &a; printf("%d %d\n", *si, (*sa)[0]);
  extern int (*gpa)[5], *gpi; printf("%d %d\n", (*gpa)[1], *gpi); for (int (*fa)[3] = gm, *fi = *fa; fi < *(fa + 1); fi++) printf("%d ", *fi); puts("");
  int (*fn)(const char *) = puts, *after = a; printf("%d\n", *after); int (*m3)[2][3] = &gm, *mi = gm[1], (*m1)[3] = *m3; printf("%d %d %d\n", (*m3)[1][0], mi[1], m1[1][2]);
  char *(*cp)[2], *cs = "hey"; char *two[2] = { "x", "yz" }; cp = &two; printf("%s %s %d\n", (*cp)[1], cs, (int)sizeof *cs); }
