/* steps and assignments of a pointer to a row
   compared with gcc */
#include <stdio.h>
static int a[4][3] = {{0,1,2},{10,11,12},{20,21,22},{30,31,32}};
static struct S { int x, y; } sa[3][2] = {{{1,2},{3,4}},{{5,6},{7,8}},{{9,10},{11,12}}};
int main(void) { int (*p)[3] = a, (*e)[3] = a + 4, s = 0, i; struct S (*q)[2] = sa;
  while (p < e) { s = s * 3 + (*p)[1]; s += **p++; } printf("%d %d\n", s, (int)(p - a));
  p = a; printf("%d ", (*p++)[1]); printf("%d ", (*++p)[2]); printf("%d ", *(*p-- + 1)); printf("%d ", (p--)[0][2]); printf("%d\n", (int)(p - a));
  printf("%d ", (++p)[1][1]); p += 2; printf("%d ", (*p)[0]); printf("%d %d\n", *(*(p -= 1) + 2), (int)sizeof *p);
  printf("%d ", (*q++)[1].y); printf("%d ", (*q)->x); printf("%d ", (*++q)[0].y); printf("%d\n", (*--q + 1)->x);
  for (i = 0, p = a; i < 4; i++, p++) printf("%d ", (*p)[i % 3] + p[0][1]); printf("\n");
  return 0; }
