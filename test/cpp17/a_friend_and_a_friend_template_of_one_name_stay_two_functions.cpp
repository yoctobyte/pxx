// friend operator== (const view &, const view &) and template <mode N>
// friend operator== (const view &, const view<B, N> &) in one class
// template: the parser took the second for a redeclaration of the first
// (in either order), and neither call found its operator (nlohmann
// json_view's comparisons).
#include <cstdio>
enum class mode { ro, rw };
template <class B, mode M> struct view {
  int x;
  friend bool operator==(const view &a, const view &b) { return a.x == b.x; }
  template <mode N> friend bool operator==(const view &a, const view<B, N> &b) { return a.x == b.x + 100; }
};
int main() {
  view<int, mode::ro> a{101}, c{101};
  view<int, mode::rw> b{1};
  std::printf("%d\n", (int)(a == b));
  std::printf("%d\n", (int)(a == c));
}
