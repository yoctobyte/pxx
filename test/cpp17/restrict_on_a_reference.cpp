// `T & __restrict r` and `T && __restrict__ x`: GNU allows restrict on a
// reference, and libstdc++'s <cxxabi.h> declares __do_upcast (...,
// __upcast_result& __restrict __result). pxx stopped at the name with
// "expected `)`", so anything including <cxxabi.h> (googletest, hence every
// ninja test file) failed.
#include <cxxabi.h>
#include <stdio.h>
#include <stdlib.h>

struct R { int v; };
static int f (R & __restrict r, const int * __restrict p) { return r.v + *p; }
static int g (int && __restrict__ x) { return x; }
typedef int & __restrict iref;
static int h (iref a) { return a * 2; }

int main ()
{
  R r { 2 };
  int k = 3;
  int st = -1;
  char *n = abi::__cxa_demangle ("_Z1fv", 0, 0, &st);
  printf ("%d %d %d %s %d\n", f (r, &k), g (4), h (k), n, st);
  free (n);
  return 0;
}
