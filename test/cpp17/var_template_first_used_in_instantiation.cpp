// equal to g++: a variable template specialization first evaluated inside
// another instantiation (libstdc++ std::find's if constexpr
// (__can_use_memchr_for_find<_ValT, _Tp>)) gets its initializer instantiated
#include <type_traits>
#include <stdio.h>
template <typename T> struct isb { enum { v = 0 }; };
template <> struct isb <char> { enum { v = 1 }; };
template <typename V, typename T> constexpr bool can = isb <V>::v && (std::is_same_v <T, V> || std::is_integral_v <T>);
struct nm { int s; };
template <typename V, typename T> int f (V *p, const T &x) {
  if constexpr (can <V, T>) { if (!(static_cast <V> (x) == x)) return 7; return 1; }
  return 2;
}
int main () { nm a; char c = 0; printf ("%d %d\n", f (&a, a), f (&c, 5)); return 0; }
