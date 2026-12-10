// Base::operator= (x) where the qualifier is a substituted template parameter
// (gcc wide-int.h generic_wide_int: storage::operator = (x)) names the
// implicit assignment, as with a named base; so do x.operator= (v) and
// p->operator= (v).
#include <stdio.h>
template <int N>
struct fws {
  long val[2]; unsigned len;
  fws () = default;
  template <typename T> fws (const T &x) { val[0] = (long) x * 3; val[1] = N; len = 1; }
};
template <typename storage>
struct gwi : public storage {
  gwi () { }
  template <typename T> gwi &operator = (const T &x) { storage::operator = (x); return *this; }
};
struct mv { int a; mv () : a (0) { } mv (int x) : a (x + 100) { } };
int main () {
  gwi <fws <7> > w; w = 5;
  mv m; m = mv (9); mv n; n = 4;
  mv o; o.operator= (3); mv q; (&q)->operator= (o);
  printf ("%ld %ld %u %d %d %d %d\n", w.val[0], w.val[1], w.len, m.a, n.a, o.a, q.a);
  return 0;
}
