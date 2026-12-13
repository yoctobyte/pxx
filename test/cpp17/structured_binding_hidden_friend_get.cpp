// a tuple-like structured binding whose get is a hidden friend template
// (LLVM's enumerate: enumerator_result's friend get<I>, with SFINAE
// defaults choosing the index or an element; two friend templates that
// differ in return type are two templates), in a class template and not
#include <cstdio>
#include <tuple>
#include <type_traits>
template <typename... R> struct er;
template <typename... R> struct er<std::size_t, R...> {
  std::size_t Idx; std::tuple<R...> St;
  template <std::size_t I, typename = std::enable_if_t<I == 0>> friend std::size_t get (const er &r) { return r.Idx; }
  template <std::size_t I, typename = std::enable_if_t<I != 0>> friend decltype (auto) get (const er &r) { return std::get<I - 1> (r.St); }
};
template <typename T> struct ew { T v; template <std::size_t I> friend int get (const ew &w) { return w.v + (int) I; } };
struct ex { int v; template <std::size_t I> friend int get (const ex &w) { return w.v + (int) I; } };
namespace std {
  template <> struct tuple_size<ex> : integral_constant<size_t, 2> {};
  template <size_t I> struct tuple_element<I, ex> { using type = int; };
  template <typename... R> struct tuple_size<er<R...>> : integral_constant<size_t, sizeof... (R)> {};
  template <size_t I, typename... R> struct tuple_element<I, er<R...>> { using type = decltype (get<I> (declval<er<R...>> ())); };
  template <typename T> struct tuple_size<ew<T>> : integral_constant<size_t, 2> {};
  template <size_t I, typename T> struct tuple_element<I, ew<T>> { using type = int; };
}
int main () {
  int v = 7;
  ew<int> w {10};
  auto [p, q] = w;
  er<std::size_t, int &> e {3, std::tuple<int &> (v)};
  printf ("%d %d\n", p, q);
  auto [i, x] = e;
  printf ("%d %d\n", (int) i, x);
  ex y {20};
  auto [c, d] = y;
  printf ("%d %d\n", c, d);
  return 0;
}
