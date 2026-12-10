// equal to g++: a trait builtin's type operand A... in a variable template's
// initializer expands per element (libstdc++ is_constructible_v)
#include <stdio.h>
#include <type_traits>
#include <variant>
struct P { P (int, double) {} };
template <class T, class... A> inline constexpr bool cv = __is_constructible (T, A...);
int main () {

  printf ("%d %d %d %d %d\n", (int) cv <double, double>, (int) cv <double>, (int) cv <P, int, double>, (int) cv <P, int>,
          (int) std::is_constructible_v <double, double>);
  return 0; }
