// equal to g++: a static member initialized by a fold over the class's pack,
// used as a base's template argument (variant's _Traits<_Types...>)
#include <type_traits>
#include <stdio.h>
template <class... Ts> struct Tr { static constexpr bool triv = (std::is_trivially_destructible_v <Ts> && ...); static constexpr bool one = true; };
template <bool, class... Ts> struct St;
template <class... Ts> struct St <true, Ts...> { int m = 7; };
template <class... Ts> struct A : St <Tr <Ts...>::one, Ts...> { int f () const { return this->m; } };
template <class... Ts> struct B : St <Tr <Ts...>::triv, Ts...> { int f () const { return this->m; } };
int main () { A <int, double> a; printf ("%d %d\n", a.f (), (int) Tr <int, double>::triv); B <int, double> b; printf ("%d\n", b.f ()); return 0; }
