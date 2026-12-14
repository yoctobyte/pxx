// An initializer_list's backing array that ends with the full-expression is
// destroyed there, each element built in place: it was a compound literal of
// bitwise copies of frame temporaries, and neither was ever destroyed (every
// std::vector<std::string> v { "a", "b" } leaked its strings). A range-for's
// list still lives through the whole loop.
#include <stdio.h>
#include <initializer_list>
#include <string>
#include <vector>
static int live = 0;
struct A { int v; A (int x) : v (x) { ++live; } A (const A &o) : v (o.v) { ++live; } ~A () { --live; } };
static int sum (std::initializer_list<A> l) { int s = 0; for (const A &a : l) s += a.v; return s + 10 * live; }
static int two (std::initializer_list<A> a, std::initializer_list<A> b) { return (int) (a.size () + b.size ()) + 10 * live; }
static int stat () { static std::vector<A> v{ A (1), A (2) }; return (int) v.size (); }
int main () {
  int s = sum ({ A (1), A (2), A (3) });
  printf ("call %d live=%d\n", s, live);
  { std::vector<A> v{ A (4), A (5) }; printf ("vec live=%d\n", live); }
  printf ("after vec live=%d\n", live);
  stat (); stat ();
  printf ("static live=%d\n", live);
  int w = two ({ A (1) }, { A (2), A (3) });
  printf ("two %d live=%d\n", w, live);
  { std::vector<std::vector<A>> vv{ { A (1), A (2) }, { A (3) } }; printf ("nested %zu live=%d\n", vv.size (), live); }
  printf ("after nested live=%d\n", live);
  int t = 0;
  for (const A &a : { A (1), A (2), A (3) }) t += a.v * (live >= 5);
  printf ("range-for %d\n", t);
  std::vector<std::string> sv{ "short", std::string (40, 'x') };
  printf ("strings %zu %zu\n", sv.size (), sv[1].size ());
}
