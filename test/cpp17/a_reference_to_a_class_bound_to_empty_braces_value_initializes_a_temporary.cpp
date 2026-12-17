// A reference to a class without a user constructor bound to empty
// braces, and a direct-initialization from empty braces, make a
// value-initialized object: fmt format-test's `const incomplete_type &
// external_instance = {};` had "no constructor of incomplete_type takes
// <none>".
#include <cstdio>
struct inc;
extern const inc &ext;
struct inc {};
const inc &ext = {};
struct P { int a, b; double d; };
const P &rp = {};
int main () {
  P q ({});
  const P &lp = {};
  P w ({1, 2, 3.5});
  std::printf ("%d %d %g %d %d %g %d %d %g %d\n", rp.a, rp.b, rp.d, q.a, q.b, q.d, lp.a + w.a, w.b, w.d, (int) sizeof (ext));
}
