// equal to g++: a narrowing conversion in a braced list is a substitution
// failure (std::variant's _Build_FUN: _Arr<int>{{double}} is ill-formed)
#include <type_traits>
#include <utility>
#include <stdio.h>
template <class T> struct Arr { T x[1]; };
template <class T, class U, class = void> struct c1 : std::false_type { };
template <class T, class U> struct c1 <T, U, std::void_t <decltype (Arr <T> {{std::declval <U> ()}})> > : std::true_type { };
template <class T, class U, class = void> struct c2 : std::false_type { };
template <class T, class U> struct c2 <T, U, std::void_t <decltype (Arr <T> {std::declval <U> ()})> > : std::true_type { };
template <class T, class = void> struct c3 : std::false_type { };
template <class T> struct c3 <T, std::void_t <decltype (Arr <T> {})> > : std::true_type { };
int main () {
  Arr <double> a = Arr <double> {{2.5}};
  printf ("%g %d %d %d %d %d\n", a.x[0], (int) c1 <double, double>::value, (int) c1 <int, double>::value, (int) c2 <double, double>::value, (int) c3 <int>::value,
    (int) std::is_same <decltype (Arr <int> {{1}}), Arr <int> >::value);
  return 0;
}
