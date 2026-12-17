// A value parameter substituted into an explicit template argument list
// (std::get<I> (declval<Tp> ()), I deduced) is a value: by-type get<_Tp,
// _Up> (pair) is not viable for it. Every by-type get took it and the call
// had no viable function (fmt ranges.h get_formatters, a std::map).
#include <cstdio>
#include <utility>
#include <tuple>
#include <type_traits>
using P = std::pair<const char, double>;
template <typename Tp, std::size_t... Is> auto f (std::index_sequence<Is...>) -> std::tuple<decltype (std::get<Is> (std::declval<Tp> ()))...>;
int main () {
  using A = decltype (std::get<0> (std::declval<P> ()));
  using B = decltype (std::get<1> (std::declval<P &> ()));
  using C = decltype (f<P> (std::index_sequence<0, 1> ()));
  std::printf ("%d %d %d\n", (int) std::is_same<A, const char &&>::value, (int) std::is_same<B, double &>::value,
               (int) std::is_same<C, std::tuple<const char &&, double &&>>::value);
}
