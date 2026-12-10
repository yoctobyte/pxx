// (T)e and static_cast<T>(e) to a class T from another type construct a T
// (direct-initialization, [expr.static.cast]/4). Only T(e) did: (S)9 / (S)10
// stayed an int passed to S::operator/ (gcc predict.cc, sreal).
#include <stdio.h>
#include <stdint.h>
struct S {
  int64_t m; int e;
  S () : m (-1), e (-1) {}
  S (int64_t sig, int exp = 0) : m (sig), e (exp) {}
  S operator/ (const S &o) const { return S (m * 100 / o.m, e - o.e); }
  S operator* (const S &o) const { return S (m * o.m, e + o.e); }
};
static S half () { return (S) 1 / (S) 2; }
int main () {
  S t;
  t = (S)9 / (S)10;
  S u = (S) 3 * S (4);
  S w = half ();
  S v = static_cast<S> (5);
  printf ("%ld\n", (long) v.m);
  printf ("%ld %d %ld %d %ld\n", (long) t.m, t.e, (long) u.m, u.e, (long) w.m);
  return 0;
}
