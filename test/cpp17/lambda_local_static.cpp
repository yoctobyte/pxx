// A lambda naming its enclosing function's block-scope statics (not
// captured): the lambda body is a C function of its own, so the static was
// undeclared there (gcc ira-color.cc assign_hard_reg's costs[]).
#include <stdio.h>
#include <string.h>
struct P { int x, y; };
static int run (int n) {
  static int costs[8];
  static int calls = 0;
  static const int w[4] = { 1, 2, 3, 4 };
  static P origin = { 5, 6 };
  memset (costs, 0, sizeof costs);
  calls++;
  auto add = [&] (int r) { if (r >= 0) costs[r % 8] += w[r % 4] + origin.x; };
  auto bump = [] () { return ++calls; };
  for (int i = 0; i < n; i++) add (i);
  int s = 0;
  for (int i = 0; i < 8; i++) s += costs[i] * (i + 1);
  return s + bump () * 1000;
}
int main () { printf ("%d %d\n", run (5), run (11)); return 0; }
