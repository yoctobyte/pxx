// equal to g++: constexpr evaluation through a local constexpr array
// (libstdc++'s __find_uniq_type_in_pack)
#include <stdio.h>
#include <stddef.h>
template <class T, class... Ts> constexpr size_t fu () {
  constexpr size_t sz = sizeof... (Ts);
  constexpr bool found[sz] = { __is_same (T, Ts) ... };
  size_t n = sz;
  for (size_t i = 0; i < sz; ++i) { if (found[i]) { if (n < sz) return sz; n = i; } }
  return n; }
template <class T, class... Ts> inline constexpr bool once = fu <T, Ts...> () < sizeof... (Ts);
template <class... Ts> struct V { template <class T> static constexpr bool once1 = ::once <T, Ts...>; };
int main () { printf ("%zu %zu %d %d\n", fu <double, int, double> (), fu <char, int, double> (), (int) once <double, int, double>, (int) V <int, double>::once1 <double>);
  static_assert (fu <double, int, double> () == 1, "");
  return 0; }
