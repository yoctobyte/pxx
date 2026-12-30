/* Output as gcc. bug-c-a-plain-char-bitfield-reads-unsigned */
#include <stdio.h>
struct s { char c : 4; signed char d : 4; char e; short f : 5; int g : 6; long h : 7; unsigned char i : 3; };
int main(void) { int a[5] = { 1, 2, 3, 4, 5 };
  struct s v = { -3, -3, -3, -3, -3, -3, -3 }; printf("%d %d %d %d %d %d %d\n", v.c, v.d, v.e, v.f, v.g, (int)v.h, v.i);
  int (*pa)[5] = &a, *pi = *pa + 1; printf("%d\n", pi[-1]);
  int (*pb)[5] = &a; int *pj = *pb + 1; printf("%d\n", pj[-1]);
  int (*pc)[5] = &a, *pk = &(*pc)[1]; printf("%d\n", pk[-1]);
  int (*pd)[5] = &a, *pl = *pd; printf("%d\n", pl[1]);
  int (*pe)[5] = &a, z = (*pe)[2], *pm = a + 1; printf("%d %d\n", z, *pm);
  int (*pf)[5], *pn; pf = &a; pn = *pf + 1; printf("%d %d\n", *pn, pn[1]);
  int m[2][5] = { { 0 }, { 6, 7 } }, (*pg)[5] = m, *po = pg[1]; printf("%d %d\n", *po, po[1]);
  int (*fp)(const char *) = puts, *pq = a + 2, **pr = &pq; printf("%d %d\n", *pq, **pr); }
