/* gcc's older `name: value` designators, at file scope and in a block. */
#include <stdio.h>
struct p { int x, y; };
struct s { int a, b; struct p q; char n[4]; int (*f)(const char *); };
struct s v = { b: 2, a: 1, f: puts }, w = { .a = 1, b: 2, q: { y: 9, x: 8 }, n: "ab" };
struct s t[2] = { { a: 5 }, [1] = { b: 6, 7 } };
static struct { union { int i; long l; } u; int k; } un = { u: { l: 5 }, k: 3 };
int main(void) {
  int c = 1;
  struct s z = { .a = 1, b: c ? 4 : 5, q: { 1, y: c } };
  struct p *lit = &(struct p){ y: 3, x: c };
  printf("%d %d %d %d %d %d %s\n", v.a, v.b, w.b, w.q.x, w.q.y, w.n[1], w.n);
  printf("%d %d %d %d %d %ld %d\n", t[0].a, t[1].b, t[1].q.x, z.b, z.q.y, un.u.l, un.k);
  printf("%d %d\n", lit->x, lit->y);
  v.f("called");
  return 0;
}
