// new T { a, b, {} } of an aggregate and new T[n]{} (gcc tree-ssa-sccvn,
// read-rtl, cfgexpand); a mem-initializer naming a field of an anonymous
// union (gcc gimple-ssa-backprop usage_info : flag_word (0)), nested ones
// too; and switch (auto x = e) (gcc tree-ssa-alias).
#include <stdio.h>
#include <new>
struct pd { long o; long s; pd *c[2]; };
struct en { int a; int b; };
struct mv { int k; const char *s; };
class ui { public: ui () : flag_word (5) { } union { struct { unsigned a : 1; unsigned b : 1; } flags; unsigned flag_word; }; };
struct nest { nest () : y (7), z (8) { } int x = 1; union { struct { int y; int z; }; long l; }; };
int g () { return 2; }
int main () {
  alignas (pd) char buf[sizeof (pd)]; pd *r = new (buf) pd { 3, 4, {} };
  en *e = new en[3]{};
  mv *m = new mv { 7, "x" };
  en *f = new en{};
  int *q = new int{9};
  printf ("%ld %ld %d %d %s %d %d\n", r->o, r->s + (r->c[1] == 0), e[2].b, m->k, m->s, f->a, *q);
  ui u; nest n; int res = 0;
  switch (auto v = g ()) { case 2: res = v * 10; break; default: res = -1; }
  printf ("%u %d %d %d %d\n", u.flag_word, n.x, n.y, n.z, res);
}
