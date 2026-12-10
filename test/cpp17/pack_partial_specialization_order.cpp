// equal to g++: libstdc++'s _Nth_type without __type_pack_element: an empty
// variadic primary, partial specializations with packs, ordered (a synthesized
// pack is matched only by a pack)
#include <stdio.h>
#include <stddef.h>
template <class A, class B> struct same { static const int v = 0; };
template <class A> struct same <A, A> { static const int v = 1; };
template <size_t N, class... Ts> struct Nth { };
template <class T0, class... R> struct Nth <0, T0, R...> { using type = T0; };
template <class T0, class T1, class... R> struct Nth <1, T0, T1, R...> { using type = T1; };
template <class T0, class T1, class T2, class... R> struct Nth <2, T0, T1, T2, R...> { using type = T2; };
template <size_t N, class T0, class T1, class T2, class... R> struct Nth <N, T0, T1, T2, R...> : Nth <N - 3, R...> { };
template <class T0, class T1, class T2, class... R> struct Nth <0, T0, T1, T2, R...> { using type = T0; };
template <class T0, class T1, class T2, class... R> struct Nth <1, T0, T1, T2, R...> { using type = T1; };
int main () {
  printf ("%d %d %d %d %d\n", same <Nth <0, int, double>::type, int>::v, same <Nth <1, int, double>::type, double>::v,
    same <Nth <1, int, double, char>::type, double>::v, same <Nth <2, int, double, char>::type, char>::v,
    same <Nth <4, int, double, char, long, short>::type, short>::v);
  return 0; }
