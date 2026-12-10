// A range-for over a braced list iterates a std::initializer_list<E>, E
// deduced from the first element (gcc read-rtl.cc
// `for (auto attrs : { codes.attrs, ints.attrs, modes.attrs })`): it
// failed with "`begin` was not declared".
#include <stdio.h>
#include <initializer_list>
struct H { int v; };
int main () { int a = 1, b = 2, c = 3, s = 0; for (auto x : { a, b, c }) s += x;
  H h1 = { 10 }, h2 = { 20 }; H *p1 = &h1, *p2 = &h2; for (auto *hp : { p1, p2 }) s += hp->v;
  for (const char *t : { "ab", "cde" }) s += t[1];
  printf ("%d\n", s); return 0; }
