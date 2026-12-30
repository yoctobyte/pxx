/* Every way to write a pointer to a row (array, variable, cast, field, call,
   conditional, &a[0], ..) x every operation on it, compared with gcc.
   bug-c-arithmetic-on-a-cast-to-pointer-to-array */
#include <stdio.h>
struct N { int k; struct N *next; };
static struct N n1 = {7, 0}, n2 = {8, &n1};
static struct N *tab[2][2] = {{&n1, &n2}, {&n2, &n1}};
static short sh[3] = {5, 6, 7}; static short *ps[2][2] = {{sh, sh + 1}, {sh + 2, sh}};
static short *s0 = sh + 1; static short **pps[2][2] = {{&s0, &s0}, {&s0, &s0}};
struct H { struct N *t[2][2]; short *q[2][2]; } h = {{{&n1, &n2}, {&n2, &n1}}, {{sh, sh + 1}, {sh + 2, sh}}};
int main(void) {
  void *v = tab, *w = ps, *x = pps; struct N *(*p)[2] = tab; short *(*q)[2] = ps; short **(*r)[2] = pps;
  printf("%d %d\n", (*(*(tab + 1) + 1))->k, (*(*(p + 1)))->next->k);
  printf("%d\n", ((struct N *(*)[2])v)[1][0]->next->k);
  printf("%d\n", (*(*((struct N *(*)[2])v + 1)))->k);
  printf("%d %d\n", ***(ps + 1), ***(q + 1));
  printf("%d %d\n", ***((short *(*)[2])w + 1), *((short *(*)[2])w)[1][0]);
  printf("%d\n", *(**(q + 1) - 1));
  printf("%d %d\n", ***(h.q + 1), (**(h.t + 1))->k);
  printf("%d %d\n", (int)sizeof ***(q + 1), (int)sizeof ***(ps + 1));
  printf("%d\n", (int)sizeof ***((short *(*)[2])w + 1));
  printf("%d %d\n", ***(&ps[0] + 1), (**(&tab[1]))->k);
  return 0;
}
