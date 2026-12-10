// Virtual bases constructed and destroyed as Itanium has it: complete-object
// (C1/D1) and base-object (C2/D2, taking a VTT) flavours. A diamond
// C : A, B (both virtual V): A and B as subobjects store their vptrs from
// C's VTT (construction vtables), V is built once by C, virtual calls and
// deletes through V* adjust through virtual thunks. Was a compile error
// (before that a silent miscompile: 4320 for 4030).
#include <stdio.h>
struct V {
  int v;
  V () : v (10) {}
  V (int x) : v (x) {}
  virtual ~V () { printf ("~V %d\n", v); }
  virtual int f () { return 1; }
  virtual int g (int k) { return k; }
};
struct A : virtual V {
  int a;
  A () : a (20) {}
  A (int x) : V (x * 2), a (x) {}
  ~A () { printf ("~A %d\n", a); }
  int f () override { return a + v; }
};
struct B : virtual V {
  long pad[3];
  int b;
  B () : b (300) { pad[0] = pad[1] = pad[2] = 0; }
  ~B () { printf ("~B %d\n", b); }
  int g (int k) override { return b + k + v; }
};
struct C : A, B {
  int c;
  C () : c (4000) {}
  C (int x) : V (x), A (x + 1), c (x * 100) {}
  ~C () { printf ("~C %d\n", c); }
};
struct I : virtual V { int i = 7; };            /* implicit ctor and dtor */
struct J : I { int j = 8; };
struct K : J, virtual B { int k = 9; int g (int n) override { return n + k + j + i + v; } };
int main () {
  C *c = new C;
  V *q = c;
  printf ("%d %d %d %d\n", q->f (), q->g (5), c->a, c->b);
  delete q;
  C c2 (3);
  V &r = c2;
  printf ("%d %d %d %d\n", r.f (), r.g (1), c2.v, c2.a);
  K kk;
  V *pk = &kk;
  printf ("%d %d %d\n", pk->g (2), pk->f (), kk.b);
  J jj;
  printf ("%d %d\n", jj.v, jj.i + jj.j);
  return 0;
}
