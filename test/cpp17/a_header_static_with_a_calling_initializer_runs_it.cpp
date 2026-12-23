// A static in a program header whose initializer makes a call is
// initialized though nothing names it; doctest registers its reporters this
// way, and without it every doctest program printed nothing.
#include "a_header_static_with_a_calling_initializer_runs_it.h"
int main () {
  for (auto &e : reg::table ()) std::printf ("%s %d\n", e.first.c_str (), e.second);
  std::printf ("entries %d\n", (int) reg::table ().size ());
  return 0;
}
