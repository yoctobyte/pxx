// equal to g++: assigning a braced list picks the move assignment (the list
// makes a temporary, and T&& binding it beats const T&: [over.ics.rank]/3.2.3),
// gcc c-parser.cc `tok = {}`, late-combine.cc `move_range = { a, b }`
#include <stdio.h>
struct tok { int type; long loc; };
struct rng { int a, b; rng () : a (0), b (0) { } rng (int x, int y) : a (x), b (y) { } };
struct chg { rng r; };
int main () {
  tok t; t.type = 3; t.loc = 9; t = {}; t.type = 4;
  chg c; c.r = { 5, 6 };
  rng q; q = {};
  printf ("%d %ld %d %d %d\n", t.type, t.loc, c.r.a, c.r.b, q.b);
  return 0;
}
