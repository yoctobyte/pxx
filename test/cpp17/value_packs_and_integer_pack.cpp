// Non-type template parameter packs: deduced from a class argument
// (g (ix<I...>) against ix<0, 1>), given explicitly (g<5, 6> ()), made
// by gcc's __integer_pack (N)... (make_index_sequence, _Build_index_tuple,
// so std::pair's piecewise constructor and map::operator[]), and a
// sizeof... (T) template argument folded under its instance (tuple_size).
#include <stdio.h>
#include <map>
#include <tuple>
#include <utility>
template <size_t... I> struct ix { };
template <size_t... I> int g (ix<I...>) { return (int) (sizeof... (I) * 10 + (0 + ... + I)); }
template <size_t... I> int e () { return (0 + ... + (int) I); }
template <size_t... I, size_t... J> int two (ix<I...>, ix<J...>) { return (int) (sizeof... (I) * 10 + sizeof... (J)); }
template <size_t N> struct bt { typedef ix<__integer_pack (N)...> type; };
template <size_t N> struct ic { static constexpr size_t value = N; };
template <class... T> struct cnt : ic<sizeof... (T)> { };
struct K { int v; K (int a) : v (a) { } };
int main () {
  bt<3>::type z;
  printf ("%d %d %d %d %d\n", g (ix<0, 1> ()), g (ix<> ()), e<5, 6> (), two (ix<0, 1> (), ix<7> ()), g (z));
  printf ("%d %d %d\n", (int) std::is_same<std::make_index_sequence<2>, std::index_sequence<0, 1>>::value, (int) std::tuple_size<std::tuple<int, int, char>>::value, (int) cnt<int, int>::value);
  int k = 4;
  std::pair<const int, K> p (std::piecewise_construct, std::forward_as_tuple (k), std::forward_as_tuple (9));
  std::map<int, int> m; m[3] = 30; m[1] += 5;
  printf ("%d %d %d %d %d\n", p.first, p.second.v, (int) m.size (), m[3], m[1]);
}
