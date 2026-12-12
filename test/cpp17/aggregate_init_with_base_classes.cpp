// C++17 aggregates may have public bases: the leading initializers belong
// to the bases in order, braced or by brace elision, and bases the list
// leaves out are value-initialized.
#include <stdio.h>
#include <string.h>
struct B { int a; int z; };
struct C { char tag[4]; short s = 7; };
struct E {};
struct D : B { int b; };
struct M : B, C { int m[2]; unsigned bf : 3; };
struct K { K () : k (42) {} int k; };
struct W : K { int w; };
struct X : E { int x; };
struct N : D { long n; };
static int seven () { return 7; }
D gd{{1, 2}, 3};
M gm{{4}, {"ab"}, {5, 6}, 5};
N gn{{{8, 9}, 10}, 11};
int main ()
{
  D d{{1}, 2};
  D e{3, 4, 5};             // brace elision into B
  D f{};
  M m{{seven (), 1}, {"xy", 2}, {3, 4}, 6};
  M m2{};
  W w{{}, 9};
  X x{{}, 12};
  N n{{{1, 2}, 3}, 4};
  D arr[2] = {{{1, 2}, 3}, {{4, 5}, 6}};
  printf ("%d %d %d | %d %d %d | %d %d %d\n", d.a, d.z, d.b, e.a, e.z, e.b, f.a, f.z, f.b);
  printf ("%d %d %s %d %d %d %u | %d %d\n", m.a, m.z, m.tag, m.s, m.m[0], m.m[1], m.bf, m2.s, m2.a);
  printf ("%d %d %d | %d %d %d %ld\n", w.k, w.w, x.x, n.a, n.z, n.b, n.n);
  printf ("%d %d %d %d\n", arr[0].a, arr[0].b, arr[1].z, arr[1].b);
  printf ("%d %d %d | %d %s %d %d %u | %d %ld\n", gd.a, gd.z, gd.b, gm.a, gm.tag, gm.s, gm.m[1], gm.bf, gn.b, gn.n);
  return 0;
}
