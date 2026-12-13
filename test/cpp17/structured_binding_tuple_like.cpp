// structured bindings of tuple-like types: std::tuple through std::get,
// a user class with a member get and its own tuple_size specialization,
// and a range-for over tuples (LLVM's zip: `for (auto [x, y] : zip (a, b))`)
#include <cstdio>
#include <tuple>
#include <utility>
#include <vector>
struct P3 {
  int a, b, c;
  template <std::size_t I> int get () const { return I == 0 ? a : I == 1 ? b : c; }
};
namespace std {
  template <> struct tuple_size<P3> : std::integral_constant<std::size_t, 3> {};
  template <std::size_t I> struct tuple_element<I, P3> { using type = int; };
}
struct Agg { int x; long y; };
auto mk () { return std::make_tuple (3, 4L, 'c'); }
int main () {
  auto [a, b] = std::make_tuple (1, 2);
  auto [c, d, e] = mk ();
  std::tuple<int, int> t (5, 6);
  auto &[f, g] = t;
  f = 50;
  auto [h, i, j] = P3 {7, 8, 9};
  auto [k, l] = std::make_pair (10, 11);
  auto [m, n] = Agg {12, 13};
  std::vector<std::tuple<int, int>> v {{1, 2}, {3, 4}};
  int s = 0;
  for (auto [x, y] : v) s += x * y;
  printf ("%d %d %d %ld %c %d %d %d %d %d %d %d %d %ld %d\n", a, b, c, d, e, std::get<0> (t), g, h, i, j, k, l, m, n, s);
  return 0;
}
