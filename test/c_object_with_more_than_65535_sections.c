#include <stdio.h>
/* With --function-sections every variable below is a section of its own, and a
   pointer's has a relocation section too: about 72000, more than the 16 bits
   of an ELF symbol's section number. */
#define E1(M, n) M(n##0) M(n##1) M(n##2) M(n##3) M(n##4) M(n##5) M(n##6) M(n##7) M(n##8) M(n##9)
#define E2(M, n) E1(M, n##0) E1(M, n##1) E1(M, n##2) E1(M, n##3) E1(M, n##4) E1(M, n##5) E1(M, n##6) E1(M, n##7) E1(M, n##8) E1(M, n##9)
#define E3(M, n) E2(M, n##0) E2(M, n##1) E2(M, n##2) E2(M, n##3) E2(M, n##4) E2(M, n##5) E2(M, n##6) E2(M, n##7) E2(M, n##8) E2(M, n##9)
#define ALL(M) E3(M, 11) E3(M, 12) E3(M, 13) E3(M, 14) E3(M, 15) E3(M, 16) E3(M, 17) E3(M, 18) E3(M, 19) E3(M, 20) E3(M, 21) E3(M, 22) \
  E3(M, 23) E3(M, 24) E3(M, 25) E3(M, 26) E3(M, 27) E3(M, 28) E3(M, 29) E3(M, 30) E3(M, 31) E3(M, 32) E3(M, 33) E3(M, 34)
#define DEF(n) static int v##n; int *p##n = &v##n;
#define REF(n) &p##n,
#define VAL(n) &v##n,
ALL(DEF)
static int **const ps[] = { ALL(REF) };
static int *const vs[] = { ALL(VAL) };
int main(void) {
  int n = sizeof ps / sizeof *ps, bad = 0;
  for (int i = 0; i < n; i++) **ps[i] += i;
  for (int i = 0; i < n; i++) if (*ps[i] != vs[i] || *vs[i] != i) bad++;
  printf("%d %d %d %d\n", n, bad, *p11000, *p34999);
  return 0;
}
