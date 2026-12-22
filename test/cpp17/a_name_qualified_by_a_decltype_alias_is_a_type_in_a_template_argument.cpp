// X::name, X an alias of a decltype outside any template, is a type in a
// template argument when it names one: the parser took the qualifier for
// dependent and std::is_same<N2::ct, int> for a value argument (0).
#include <cstdio>
#include <type_traits>
struct G { using ct = int; };
using N2 = decltype (G ());
int main () {
  using K2 = decltype (G ());
  K2::ct a = 5;
  using T2 = K2::ct;
  std::printf ("%d %d %d %d\n", (int) std::is_same<N2::ct, int>::value, (int) std::is_same<K2::ct, int>::value, (int) sizeof (a), (int) std::is_same<T2, int>::value);
}
