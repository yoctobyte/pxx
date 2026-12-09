#include <stdio.h>
#include <stdlib.h>
// a user move constructor and no copy constructor: the implicit copy is
// deleted, so an xvalue is moved (never copied memberwise; with a heap
// pointer a memberwise copy is a double free)
struct B { int v; B(int x) : v(x) {} B(B &&o) noexcept : v(o.v) { o.v = 0; printf("move\n"); } };
struct H { int *p; H(int x) : p((int *)malloc(sizeof(int))) { *p = x; } H(H &&o) noexcept : p(o.p) { o.p = nullptr; } ~H() { free(p); } };
static H make(int x) { H h(x); return h; }
static int take(H h) { return h.p ? *h.p : -1; }
int main() {
  B a(1);
  B c(static_cast<B &&>(a));
  printf("%d %d\n", a.v, c.v);
  H h = make(7);
  H g(static_cast<H &&>(h));
  printf("%d %d\n", h.p ? 1 : 0, *g.p);
  printf("%d\n", take(static_cast<H &&>(g)));
  printf("%d\n", g.p ? 1 : 0);
  return 0;
}
