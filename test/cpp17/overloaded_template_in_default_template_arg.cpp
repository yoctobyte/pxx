// A default template argument that calls an overloaded function template
// with explicit arguments, \x60bool _Valid = __valid_args<_UElements...>()\x60
// in tuple's forwarding constructor: the overload that takes those
// arguments is the one evaluated (it was the newest only, so a
// single-element tuple had no forwarding constructor:
// std::tuple<int&&>, std::forward_as_tuple).
#include <stdio.h>
#include <tuple>
#include <type_traits>

template <bool B, class T = void> struct en {};
template <class T> struct en<true, T> { typedef T type; };
template <bool B, class T = void> using en_t = typename en<B, T>::type;

template <class... E> struct Tp {
  template <class U> static constexpr bool va() { return sizeof...(E) == 1 && !std::is_same<Tp, std::__remove_cvref_t<U> >::value; }
  template <class, class, class... R> static constexpr bool va() { return (sizeof...(R) + 2) == sizeof...(E); }
  int k = 0;
  template <class... U, bool Ok = va<U...>(), en_t<Ok, bool> = true> Tp(U &&...) : k(10 + (int)sizeof...(U)) {}
};

int main() {
  Tp<long> one(5);
  Tp<int, int> two(1, 2);
  int a = 3;
  auto t = std::forward_as_tuple(a);
  std::get<0>(t) = 7;
  std::tuple<int &&> r(5);
  printf("%d %d %d %d\n", one.k, two.k, a, std::get<0>(r));
  return 0;
}
