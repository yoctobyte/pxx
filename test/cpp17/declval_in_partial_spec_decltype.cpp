// equal to g++: std::declval in a partial specialization's decltype
// (its trailing decltype(__declval<_Tp>(0)) is looked up where it was written)
#include <type_traits>
#include <utility>
#include <stdio.h>
template <class U> U &&dv ();
template <class T, class U, class = void> struct p1 : std::false_type { };
template <class T, class U> struct p1 <T, U, std::void_t <decltype (T (std::declval <U> ()))> > : std::true_type { };
template <class T, class U, class = void> struct b1 : std::false_type { };
template <class T, class U> struct b1 <T, U, std::void_t <decltype (T {dv <U> ()})> > : std::true_type { };
template <class T, class U, class = void> struct b2 : std::false_type { };
template <class T, class U> struct b2 <T, U, std::void_t <decltype (T {std::declval <U> ()})> > : std::true_type { };
int main () {
  printf ("%d %d %d\n", (int) p1 <double, double>::value, (int) b1 <double, double>::value, (int) b2 <double, double>::value);
  return 0;
}
