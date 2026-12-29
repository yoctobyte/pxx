/* 2[a], c[hex], 1["abc"] */
#include <stdio.h>
struct S { int k[3]; char *n; };
int g[2][2] = { { 1, 2 }, { 3, 4 } };
static const char hex[] = "0123456789abcdef";
int main(void) {
  struct S s = { { 7, 8, 9 }, "nm" }, *p = &s, t[2] = { { { 1 } }, { { 5 } } };
  unsigned char c = 11; int a[3] = { 1, 2, 3 }, *q = a + 1, i = 1;
  1[p->k] = 5; i[a] += 4; ++0[q];
  printf("%d %d %d %d %d %d\n", 1[p->k], 2[s.k], 1[g][0], i[a], 1[t].k[0], (-1)[q]);
  printf("%c %c %c %s\n", c[hex], 2["xyz"], 1[s.n], &1["abc"]);
  return 0;
}
