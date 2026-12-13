// new T[n]{a, b} copy-initializes each element from its item and
// value-initializes the rest ([expr.new]/18, [dcl.init.aggr]/5). pxx took
// the whole list as one constructor call (no viable F (F, F)) and its
// lowering ignored the list: llvm APFloat.cpp:4868's
// `new APFloat[2]{APFloat(semIEEEdouble), APFloat(semIEEEdouble)}`, a class
// with no default constructor, which a constant count the list fills
// never needs. Runtime counts, destructors (the array cookie), aggregates,
// default member initializers and scalars too.
#include <stdio.h>
#include <string>
static int live = 0;
struct D {
  int k;
  D () : k (-1) { ++live; }
  D (int x) : k (x) { ++live; }
  D (const D &o) : k (o.k) { ++live; }
  ~D () { --live; }
};
struct A { int a, b; };
struct Z { int z = 9; std::string s; };
struct Sem { int k; };
static const Sem s1{1}, s2{2};
struct F {
  int k;
  F (const Sem &s) : k (s.k) {}
  F (const Sem &s, int i) : k (s.k * 10 + i) {}
  F (const F &o) = default;
  F (F &&o) = default;
};
struct I { int a; I (int x) : a (x) {} };
int main (int argc, char **) {
  F *f = new F[2]{F (s1), F (s2)};
  I *i = new I[3]{4, 5, 6};
  int *p = new int[3]{7, 8};
  printf ("%d %d %d %d %d %d\n", f[0].k, f[1].k, i[0].a, i[2].a, p[1], p[2]);
  delete[] f; delete[] i; delete[] p;
  unsigned n = 3 + (unsigned) argc;
  D *d = new D[n]{1, D (2)};
  printf ("%d %d %d %d live=%d\n", d[0].k, d[1].k, d[2].k, d[n - 1].k, live);
  delete[] d;
  printf ("live=%d\n", live);
  A *a = new A[3]{{1, 2}, {3}};
  printf ("%d %d %d %d %d\n", a[0].b, a[1].a, a[1].b, a[2].a, a[2].b);
  delete[] a;
  Z *z = new Z[2]{{4, "x"}};
  printf ("%d %s %d %d\n", z[0].z, z[0].s.c_str (), z[1].z, (int) z[1].s.size ());
  delete[] z;
  long *l = new long[n]{5};
  printf ("%ld %ld\n", l[0], l[n - 1]);
  delete[] l;
}
