// equal to g++: f(ip<0>, A&&...) is more specialized than f(ip<N>, A&&...)
// (variant's _Variadic_union constructors)
#include <stdio.h>
template <unsigned long N> struct ip { };
template <class... A> int f (ip <0>, A &&...) { return 0; }
template <unsigned long N, class... A> int f (ip <N>, A &&...) { return (int) N; }
template <class A> int g (ip <0>, A &&) { return 0; }
template <unsigned long N, class A> int g (ip <N>, A &&) { return (int) N; }
int main () { double d = 1; printf ("%d %d %d %d\n", f (ip <0> (), 2.5), f (ip <1> (), d), g (ip <0> (), d), g (ip <2> (), 1)); return 0; }
