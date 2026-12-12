// An unqualified call finds the functions of a namespace that a
// using-directive nominates, beside the ones declared where lookup stops
// ([namespace.udir]/2): with `using namespace std;` at file scope,
// `remove (v.begin (), v.end (), 2)` must see std::remove next to stdio's
// ::remove (const char *). pxx took only ::remove: "no viable function"
// (ninja's manifest_parser.cc). The nominated names join the scope that
// holds both, so a closer declaration still hides them.
#include <stdio.h>
#include <vector>
#include <algorithm>

namespace N {
  template <typename T> int f (T, T, int c) { return c; }
  int g (double) { return 20; }
  int h (int) { return 30; }
}
int f (const char *) { return 1; }
int g (int) { return 10; }

using namespace std;
using namespace N;

namespace X {
  int g (long) { return 40; }
  int call_g () { return g (1.5); }   // X::g hides ::g and N::g: 40
}

int local_directive ()
{
  namespace M = N;
  using namespace M;
  return h (1);
}

int main ()
{
  vector<int> v { 1, 2, 3, 2 };
  vector<int>::iterator e = remove (v.begin (), v.end (), 2);
  printf ("%d %d %d %d %d %d %d\n", f ("x"), f (1, 2, 3), g (1), g (1.5), X::call_g (), local_directive (),
          (int) (e - v.begin ()));
  return 0;
}
