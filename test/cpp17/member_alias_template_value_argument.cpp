// equal to g++: a member alias with a value argument and a class pack
#include <stdio.h>
#include <type_traits>
template <class... Ts> struct L { };
template <class T> struct W { template <int N> using v = L <T>; template <class U> using u = L <T>; };
int main () { W <int>::v <1> a; W <int>::u <char> b; (void) a; (void) b;
  printf ("%d %d\n", (int) std::is_same_v <W <int>::v <1>, L <int> >, (int) std::is_same_v <W <int>::u <char>, L <int> >); return 0; }
