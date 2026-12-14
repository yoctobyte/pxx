// The backing array of an initializer_list variable (`auto l = { ... }`,
// `std::initializer_list<A> l = ...`) or a range-for's braced range lives
// as long as the variable or the loop, and is destroyed with the block:
// it was a compound literal never destroyed. break, and a return from inside
// the loop, destroy it too.
#include <stdio.h>
#include <initializer_list>
#include <string>
static int live = 0;
struct A { int v; A (int x) : v (x) { ++live; } A (const A &o) : v (o.v) { ++live; } ~A () { --live; } };
static int find (int want) {
  for (const A &a : { A (1), A (2), A (3) }) if (a.v == want) return a.v * 10 + live;
  return -live;
}
int main () {
  { auto l = { A (7), A (8) }; printf ("auto %zu live=%d\n", l.size (), live); }
  printf ("after auto live=%d\n", live);
  { std::initializer_list<A> l2 = { A (1) }; printf ("il live=%d\n", live); }
  printf ("after il live=%d\n", live);
  int t = 0;
  for (int r = 0; r < 3; ++r)
    for (const A &a : { A (1), A (2), A (3) }) { if (a.v == 2) break; t += a.v + live; }
  printf ("loops %d live=%d\n", t, live);
  int f2 = find (2), f9 = find (9);
  printf ("find %d %d live=%d\n", f2, f9, live);
  std::string acc;
  for (const std::string &s : { std::string ("ab"), std::string (30, 'z') }) acc += s;
  printf ("str %zu live=%d\n", acc.size (), live);
}
