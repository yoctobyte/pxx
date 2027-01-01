/* bug-c-pointer-to-array-shapes-that-are-still-lost */
#include <stdio.h>
typedef int (*P4)[4]; typedef P4 *PP4b; typedef int (**PP4)[4];
int b[2][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}};
struct S { P4 g[2]; PP4b b, c; PP4 a, d; P4 e, *f, h; };
int main(void) { P4 p = b; PP4b v = &p; PP4 w = &p; struct S s = {{b, b + 1}, &p, &p, &p, &p, b, &p, b}, *sp = &s;
  printf("%d %d %d %d %d\n", (**sp->b + 1)[0], (*s.c)[1][0], (**s.a + 1)[0], (*s.d)[1][1], *(**sp->b + 1));
  printf("%d %d %d %d\n", s.e[1][2], (*s.f)[1][3], s.h[1][0], (*s.g[1])[2]);
  printf("%d %d %d %d\n", (int)sizeof **s.b, (int)sizeof **s.d, (int)sizeof *s.h, (int)sizeof **s.f); return 0; }
