// a class that inherits its base constructors (`using BaseT::BaseT;`), the
// base default constructor `explicit Impl (unsigned = 0)`: `Set<int> ()`
// picks the implicit default constructor of Set over the inherited one
// ([over.match.best]/1.7, C++17); pxx found the two ambiguous and called
// the default constructor deleted (llvm DenseSet<StringRef> (), Assumptions.cpp)
#include <cstdio>
#include <initializer_list>
template <class V, class M> struct Impl {
  M map;
  explicit Impl(unsigned reserve = 0) : map(reserve) {}
  Impl(std::initializer_list<V> e) : map(e.size()) {}
  template <class It> Impl(const It &a, const It &b) : Impl(unsigned(b - a)) {}
  int size() const { return map.n; }
};
struct Map { int n; explicit Map(unsigned r) : n(int(r)) {} };
template <class V> struct Set : Impl<V, Map> {
  using BaseT = Impl<V, Map>;
  using BaseT::BaseT;
};
Set<int> get(bool b) {
  if (b) return Set<int>();
  return Set<int>{1, 2, 3};
}
int main() { Set<int> s; std::printf("%d %d %d\n", s.size(), get(true).size(), get(false).size()); }
