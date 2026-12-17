// A decltype whose operand uses a type that is itself a concrete decltype
// alias (`using iterator = decltype(std::declval<items_type>().begin());`
// with items_type = decltype(...)) is a concrete type, not dependent: its
// objects compare with the class's operator== (nlohmann unit-json_view).
#include <cstdio>
#include <utility>
template <class T> struct expr_lhs {
  const T &lhs;
  template <class R> bool operator==(const R &rhs) { return lhs == rhs; }
};
struct decomposer { template <class L> expr_lhs<const L &> operator<<(const L &l) { return {l}; } };
struct iter {
  int i = 0;
  friend bool operator==(const iter &a, const iter &b) { return a.i == b.i; }
};
struct range { iter begin() const { return {}; } };
struct view { range items() const { return {}; } };
using n_items = decltype(std::declval<view>().items());
using n_iter = decltype(std::declval<n_items>().begin());
int main() {
  using items_type = decltype(std::declval<view>().items());
  using iterator = decltype(std::declval<items_type>().begin());
  iterator first;
  iterator second;
  second.i = 2;
  using l_items = decltype(view().items());
  using l_iter = decltype(l_items().begin());
  l_iter c, e;
  n_iter g, h;
  std::printf("%d %d %d %d %d\n", (int)(first == second), (int)(decomposer() << first == first), (int)(c == e), (int)(g == h), second.i);
  return 0;
}
