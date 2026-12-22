/* (**f ()).v, a member of a double dereference of a call returning T **:
   the call had no pointer depth, so `.v` was lowered as `->v`, one load too
   many (a segfault). bug-c-member-of-a-double-dereference-of-a-call-crashes */
#include <stdio.h>
struct nd { struct nd *c[2]; int v; };
static struct nd **child(struct nd *n, unsigned i) { return &((n->c)[i]); }
static int **ich(int **p) { return p; }
int main(void) {
  struct nd a = {0}, b = {0};
  b.v = 7;
  a.c[1] = &b;
  struct nd **pp = child(&a, 1);
  int x1 = (**pp).v;
  struct nd q = **child(&a, 1);
  int y = 5; int *yp = &y;
  int x3 = **ich(&yp);
  printf("%d %d %d\n", x1, q.v, x3);
  int *x4 = &(**child(&a, 1)).v;
  printf("%d\n", *x4);
  return 0;
}
