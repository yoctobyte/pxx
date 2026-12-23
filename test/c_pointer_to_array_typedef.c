#include <stdio.h>
static int g4[3][4] = {{1,2,3,4},{5,6,7,8},{9,10,11,12}};
static int g23[2][2][3] = {{{1,2,3},{4,5,6}},{{7,8,9},{10,11,12}}};
typedef int (*rowp)[4];
typedef int row4[4]; typedef row4 *rowq;
typedef int (*m23p)[2][3];
rowp gp = &g4[1];
rowq gq = g4;
rowq gq1 = &g4[1];
int *gi = &g23[1][1][0];
m23p gm = g23;
struct S { int k; rowp r; };
static int sum_row(rowp p) { return (*p)[0] + (*p)[3]; }
static rowp next(rowp p) { return p + 1; }
static int (*row(int i))[4] { return &g4[i]; }
int main(void) {
  rowp q = g4; q++;
  rowp *pp = &q;
  struct S s = { 7, g4 };
  rowp (*rf)(int) = row;
  rowp tab[2] = { &g4[0], &g4[2] };
  m23p m = g23; m++;
  printf("%d %d %d %d\n", (*q)[1], (int)sizeof *q, (int)sizeof(rowp), (int)sizeof(*(rowp)0));
  printf("%d %d %d\n", (**pp)[2], (*pp)[1][0], (int)((char *)(*pp + 1) - (char *)*pp));
  printf("%d %d %d\n", (*gp)[3], gq[2][1], (*(gq + 1))[0]);
  printf("%d %d\n", s.r[1][1], (*(s.r + 2))[3]);
  printf("%d %d\n", sum_row(&g4[2]), (*next(g4))[2]);
  printf("%d %d\n", (*rf(2))[1], tab[1][0][2]);
  printf("%d %d %d %d\n", (*m)[1][2], gm[1][0][1], (int)sizeof *m, (int)((char *)(gm + 1) - (char *)gm));
  printf("%d %d %d\n", ((rowp)&g4[0][0])[2][3], (*gq1)[0], *gi);
  {
    typedef int row4b[4];
    row4b *gq2 = &g4[1];
    struct T { int k; rowp r; } t; t.k = 1; t.r = g4;
    printf("%d %d %d\n", (*gq2)[3], t.r[1][1], (int)sizeof *t.r);
  }
  return 0;
}
