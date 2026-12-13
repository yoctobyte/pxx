// a lambda inside a function template whose trailing return type names its
// own parameter in a dependent decltype (llvm STLExtras.h make_first_range
// / make_second_range: `[](EltTy elt) -> typename detail::
// first_or_second_type<EltTy, decltype((elt.second))>::type`). While the
// template body was instantiated the decltype was resolved at the current
// point of the body, where the lambda's parameter is no name: "`elt` was
// not declared". It is now resolved in the clone of the lambda's
// parameter list.
#include <cstdio>
#include <type_traits>
#include <utility>
#include <vector>
template <typename EltTy, typename FirstTy> struct first_or_second_type {
  using type = std::conditional_t<std::is_reference<EltTy>::value, FirstTy, std::remove_reference_t<FirstTy>>;
};
template <typename C, typename F> int apply_all(C &c, F f) { int s = 0; for (auto &e : c) s += f(e); return s; }
template <typename ContainerTy> int sum_second(ContainerTy &&c) {
  using EltTy = decltype(*std::begin(c));
  return apply_all(c, [](EltTy elt) -> typename first_or_second_type<EltTy, decltype((elt.second))>::type {
    return elt.second;
  });
}
template <class T> int plain(T t) { auto l = [](T elt) -> decltype(elt.second) { return elt.second; }; return l(t); }
template <class T> int twice(T t) {
  auto l = [](T a, T b) -> decltype(a.first + b.first) { return a.first + b.first; };
  return l(t, t);
}
int main() {
  std::vector<std::pair<int, int>> v{{1, 2}, {3, 4}};
  std::pair<int, int> p{5, 6};
  std::printf("%d %d %d\n", sum_second(v), plain(p), twice(p));
  return 0;
}
