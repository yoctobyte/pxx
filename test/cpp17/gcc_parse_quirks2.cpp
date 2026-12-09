// More parser shapes from gcc 15.2's own sources (pxx2's census).
#include <stdio.h>
#include <stdlib.h>

// a parameter named like its elaborated class, and a later `class loop`
// in the same list (cfgloopmanip.h after cfgloop.h)
class loop { public: int num; loop *superloops; };
extern void copy_loop_info (class loop *loop, class loop *target);
void copy_loop_info (class loop *loop, class loop *target) { target->num = loop->num; }
static int loop_num (class loop *loop) { return loop->num; }

// a local variable named like a struct tag, cast through the tag in one
// branch, assigned in the other (c-typeck.cc, loop-invariant.cc)
struct def { int k; };
static int f(int c) {
  struct def *def;
  if (c) def = (struct def *)calloc(1, sizeof(struct def));
  else def = NULL;
  int r = def ? 1 : 0;
  free(def);
  return r;
}

// a qualified functional cast as the first constructor argument
// (lto-partition.cc)
struct ps {
  struct metadata { bool a, b; metadata(bool x, bool y) : a(x), b(y) {} };
  int n;
  ps(metadata m, int k) : n(k + m.a + m.b) {}
};

// the parameters are in scope in a trailing return type
// (splay-tree-utils.h), and (**f()).m of a call
struct nd { nd *m_children[2]; int v; };
struct acc {
  static auto child(nd *node, unsigned int index) -> decltype(node->m_children[index]) & {
    return node->m_children[index];
  }
};
auto fr(nd *node) -> decltype(node->v) { return node->v; }

int main() {
  loop a, b;
  a.num = 5;
  copy_loop_info(&a, &b);
  printf("%d %d\n", loop_num(&b), f(1) + f(0));
  int n = 5;
  ps p (ps::metadata (true, true), n);
  printf("%d\n", p.n);
  nd x{}, y{};
  y.v = 7;
  x.m_children[1] = &y;
  printf("%d %d\n", acc::child(&x, 1)->v, fr(&y));
  return 0;
}
