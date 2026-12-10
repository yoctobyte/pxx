// unordered_map's lvalue-key operator[], count and find. operator[](const
// key_type &)'s body was cloned while a template argument in it
// instantiated another function (tuple's __assignable), which reset the
// clone state, so the rest of the body kept the pattern's parameters.
// find() is `iterator(__loc)`: direct-initialization through
// __location_type's explicit conversion function.
#include <stdio.h>
#include <unordered_map>

struct It { int *p; It () : p (nullptr) {} explicit It (int *q) : p (q) {} };
struct Loc {
  int *b;
  explicit operator It () const { return It (b); }
  explicit operator bool () const { return b != nullptr; }
};

int main () {
  int x = 5;
  Loc l{&x};
  It i (l);
  It j = It (l);
  auto k = static_cast<It> (l);
  printf ("%d %d %d %d\n", *i.p, *j.p, *k.p, (int) (bool) l);

  std::unordered_map<int, int> m;
  int key = 3;
  m[key] = 4;
  m[7] = 1;
  for (int n = 10; n < 30; n++) m[n] = n;
  const auto &c = m;
  printf ("%zu %zu %zu %d %d %d\n", m.size (), m.count (3), m.count (9),
          (int) (m.find (7) != m.end ()), c.find (3)->second, m[key] + m[29]);
  return 0;
}
