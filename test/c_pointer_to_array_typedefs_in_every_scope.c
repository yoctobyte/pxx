/* Output as gcc. bug-c-a-pointer-declared-after-a-pointer-to-array-takes-its-row */
#include <stdio.h>
typedef int (*rowp)[5]; typedef int (*matp)[2][3]; typedef char *(*strp)[2]; typedef int *IP; typedef struct { int x, y; } pt; typedef pt (*ptp)[2];
static int ga[5] = { 1, 2, 3, 4, 5 }, gm[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } }; static char *gs[2] = { "ab", "cd" }; static pt gt[2] = { { 1, 2 }, { 3, 4 } };
struct S { rowp a, b, *c; int (*d)[5], *e, f; matp g, h; ptp i, j; IP k, *l; };
rowp *gpa, gpb, *gpc; matp gma = &gm, gmb = &gm, *gmc = &gmb; strp gsa = &gs, gsb = &gs; ptp gta = &gt, gtb = &gt, *gtc = &gta; IP (*gia)[2], gib = ga, *gic = &gib;
#define SZ(x) (int)sizeof(x)
int main(void) { struct S s = { &ga, &ga, &s.a, &ga, ga + 1, 9, &gm, &gm, &gt, &gt, ga, &s.k };
  printf("%d %d %d %d %d %d %d\n", (*s.b)[1], (**s.c)[2], (*s.d)[3], *s.e, s.f, (*s.h)[1][1], (*s.j)[1].y); printf("%d %d %d %d %d %d %d\n", SZ(*s.b), SZ(*s.e), SZ(*s.h), SZ((*s.h)[0]), SZ(*s.j), SZ(*s.k), SZ(*s.l));
  gpb = &ga; gpc = &gpb; gpa = gpc; printf("%d %d %d %d\n", (*gpb)[1], (**gpc)[2], SZ(*gpb), SZ(**gpc)); printf("%d %d %d %d %d\n", (*gmb)[1][2], (**gmc)[1][0], SZ(*gmb), SZ(**gmc), SZ((*gmb)[0])); printf("%s %s %d\n", (*gsa)[1], (*gsb)[1], SZ(*gsb)); printf("%d %d %d %d\n", (*gtb)[1].x, (**gtc)[1].y, SZ(*gtb), SZ(**gtc)); printf("%d %d %d\n", gib[2], (*gic)[3], SZ(*gib));
  rowp *pa, pb = &ga, *pc = &pb, pd = pb; matp ma = &gm, mb = &gm, *mc = &mb; strp sa = &gs, sb = &gs, *sc = &sb; ptp ta = &gt, tb = &gt, *tc = &tb; pa = pc; IP (*ia)[2], ib = ga, *ic = &ib;
  printf("%d %d %d %d %d\n", (*pb)[1], (**pc)[2], (*pd)[4], SZ(*pb), SZ(*pd)); printf("%d %d %d %d %d\n", (*mb)[1][2], (**mc)[1][0], SZ(*mb), SZ(**mc), SZ((*mb)[0])); printf("%s %s %s %d\n", (*sa)[1], (*sb)[1], (**sc)[0], SZ(*sb)); printf("%d %d %d %d\n", (*tb)[1].x, (**tc)[1].y, SZ(*tb), SZ(**tc)); printf("%d %d %d\n", ib[2], (*ic)[3], SZ(*ib));
  static rowp ra, rb = &ga, *rc = &rb; ra = rb; printf("%d %d %d %d\n", (*ra)[1], (*rb)[2], (**rc)[3], SZ(*rb)); rowp arr[2] = { &ga, &ga }, one = arr[1]; printf("%d %d %d %d\n", (*arr[1])[2], (*one)[1], SZ(arr), SZ(*one)); const rowp ka = &ga, kb = &ga; printf("%d %d\n", (*kb)[3], (int)((char *)(kb + 1) - (char *)kb));
  int n = 5, (*va)[n] = &ga, *vb = ga + 2, (*vc)[n] = va; printf("%d %d %d %d\n", (*va)[1], *vb, (*vc)[4], n); for (rowp x = &ga, y = x + 1; x < y; x++) printf("%d\n", (*x)[4]); printf("%d %d\n", SZ((*(rowp)ga)), ((*(rowp)ga))[1]); IP p1 = ga, p2 = ga + 1; printf("%d %d\n", *p2, (int)(p2 - p1)); }
