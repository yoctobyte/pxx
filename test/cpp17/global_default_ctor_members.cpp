// SPDX-License-Identifier: Zlib
// A namespace-scope object with no initializer whose class has no user
// constructor but needs code to construct (a member's constructor). It was
// never constructed: `static map<unsigned, function_info *> ident_to_fn` in
// gcc gcov.cc stayed zero, and the first insert crashed. Output is compared
// with g++.
#include <cstdio>
#include <map>

struct Inner { int v; Inner () : v (42) {} };
struct Outer { Inner in; int z; };   // no user constructor
struct F { int x; };

static std::map<unsigned, F *> ident_to_fn;
std::map<int, int> counts;
Outer outer;
static Outer outers[2];

int main () {
  F f {5};
  ident_to_fn[3] = &f;
  counts[7] += 2;
  printf ("%d %zu %d %d %d %d\n", ident_to_fn[3]->x, ident_to_fn.size (), counts[7], outer.in.v, outer.z, outers[1].in.v);
  return 0;
}
