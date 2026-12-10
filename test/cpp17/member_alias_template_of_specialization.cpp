// equal to g++: member alias templates named through a concrete specialization
// (W<int>::r<char>, V<int, double>::p<char>, W<int>::v<1>) use the instance's
// arguments, also as a variable template's arguments
#include <stdio.h>
#include <type_traits>
template <class... Ts> struct L { };
template <class T> struct F { using type = T; };
template <class... Ts> struct V {
  template <class U> using p = L <U, Ts...>;
  template <class U> using q = typename F <L <Ts...> >::type;
  template <class U> using r = L <Ts...>;
  using s = L <Ts...>;
};
template <class T> struct W { template <class U> using r = L <T>; };
int main () { printf ("%d %d %d %d %d\n", (int) std::is_same_v <V <int, double>::p <char>, L <char, int, double> >, (int) std::is_same_v <V <int, double>::q <char>, L <int, double> >,
  (int) std::is_same_v <V <int, double>::r <char>, L <int, double> >, (int) std::is_same_v <V <int, double>::s, L <int, double> >, (int) std::is_same_v <W <int>::r <char>, L <int> >); return 0; }
