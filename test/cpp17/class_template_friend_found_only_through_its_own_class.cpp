// A friend defined in a class template is a hidden friend of each
// instance ([basic.lookup.argdep]/4.2): found by argument-dependent lookup
// through that instance's class, never through another instance's, nor by
// ordinary lookup. pxx put one copy per instance in the enclosing
// namespace and every copy was a candidate, so `a != b` deduced the friend
// template of every Alloc<X> in the unit; each deduction made more
// instances, and cmake cmQtAutoGenInitializer.cxx never finished.
#include <cstdio>
namespace ns {
template <class T> struct Alloc {
  int id;
  template <class U> friend bool operator!=(const Alloc &a, const Alloc<U> &b) { return a.id != b.id; }
  friend int tag(const Alloc &) { return sizeof(T); }
};
struct W { int v; };
inline int tag(W) { return 99; }
}
int main() {
  ns::Alloc<int> a{1};
  ns::Alloc<char> b{1};
  ns::Alloc<double> c{2};
  ns::Alloc<long> d{3};
  (void)d;
  std::printf("%d %d %d %d %d\n", a != b, a != c, tag(a), tag(b), tag(ns::W{0}));
  return 0;
}
