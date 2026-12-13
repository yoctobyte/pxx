// the base of a nested class defined outside its class is looked up as
// its body is, in the enclosing class: llvm IntervalMap.h:1573
// `template <...> class IntervalMap<KeyT, ValT, N, Traits>::iterator :
// public const_iterator` ("expected a base class")
#include <cstdio>
template <typename K, unsigned N> class Map {
public:
  class const_iterator { public: int pos = N; int get() const { return pos; } };
  class iterator;
  iterator make();
};
template <typename K, unsigned N>
class Map<K, N>::iterator : public const_iterator {
  friend class Map;
public:
  int twice() const { return 2 * this->get(); }
};
template <typename K, unsigned N> typename Map<K, N>::iterator Map<K, N>::make() { return iterator(); }
struct Outer {
  struct Sibling { int v = 7; };
  struct Inner;
};
struct Outer::Inner : Sibling { int w = 3; };
int main() {
  Map<int, 21> m; Outer::Inner in;
  std::printf("%d %d %d\n", m.make().twice(), in.v, in.w);
  return 0;
}
