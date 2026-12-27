#include <cstdio>
#include <initializer_list>
#include <utility>
#include <vector>
// a doubly braced initializer of a class with an initializer_list
// constructor: the inner list, not converted to one element, is the
// constructor's argument ([over.match.list] phase 2; clang TypePrinter.cpp
// static llvm::DenseMap<int, const char *> Transformation = {{ {E, "x"}, ... }};)
template <class K, class V> struct DMPair : std::pair<K, V> {
  using std::pair<K, V>::pair;
};
struct Map {
  int n = 0, sum = 0;
  Map(std::initializer_list<DMPair<int, const char *>> l) {
    for (auto &p : l) { n++; sum += p.first; }
  }
};
struct V : std::vector<int> { using std::vector<int>::vector; };
static int count(const V &v) { return (int)v.size(); }
int main() {
  V v = {4, 5};
  V w(3, 7);
  static Map m = {{{1, "a"}, {2, "b"}, {4, "c"}, {1, "a"}, {1, "a"}, {1, "a"}, {1, "a"}, {1, "a"},
                   {1, "a"}, {1, "a"}, {1, "a"}, {1, "a"}, {1, "a"}, {1, "a"}, {1, "a"}, {1, "a"}}};
  Map m2 = {{1, "a"}, {2, "b"}};
  std::printf("%d %d %d %d %d %d\n", m.n, m.sum, m2.n, count(v), count({1, 2, 3}), w[2]);
}
