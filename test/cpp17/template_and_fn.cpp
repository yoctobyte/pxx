// libstdc++'s __and_ / __or_, and the pieces they are made of, equal to g++:
// - a class whose base is decltype(a call): struct __and_ :
//   decltype(__and_fn<_Bn...>(0)), resolved for each instance
// - overloads chosen by SFINAE through an alias template over a pack of
//   enable_if_t<bool(B::value)>..., against a C-variadic f(...)
// - explicit arguments for a parameter pack (f<A, B>(0)), mangled J...E
// - a function named only inside decltype needs no definition
#include <stdio.h>
#include <type_traits>

template<class T, T v> struct ic { static constexpr T value = v; };
typedef ic<bool, true> tt;
typedef ic<bool, false> ff;
template<bool, class T = void> struct ei { };
template<class T> struct ei<true, T> { typedef T type; };
template<bool C, class T = void> using ei_t = typename ei<C, T>::type;
template<class T, class...> using first_t = T;

template<class... B> auto andf(int) -> first_t<tt, ei_t<bool(B::value)>...>;
template<class... B> auto andf(...) -> ff;
template<class... B> auto orf(int) -> first_t<ff, ei_t<!bool(B::value)>...>;
template<class... B> auto orf(...) -> tt;
template<class... B> struct and_ : decltype(andf<B...>(0)) { };
template<class... B> struct or_ : decltype(orf<B...>(0)) { };

template<class... B> int count(...) { return (int)sizeof...(B); }
template<class... B> first_t<int, ei_t<bool(B::value)>...> all(int) { return 1; }

int main() {
  printf("%d %d %d\n", (int)and_<tt, tt>::value, (int)and_<tt, ff>::value, (int)and_<>::value);
  printf("%d %d\n", (int)or_<ff, tt>::value, (int)or_<ff, ff>::value);
  printf("%d %d\n", count<tt, ff, int>(0), all<tt, tt>(0));
  printf("%d %d %d\n", (int)std::__and_<std::true_type, std::true_type>::value,
         (int)std::__and_<std::true_type, std::false_type>::value,
         (int)std::__or_<std::false_type, std::true_type>::value);
  return 0;
}
