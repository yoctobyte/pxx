// gcc's __reference_constructs_from_temporary / __reference_converts_from_
// temporary (T, U): T a reference bound to a temporary made from a U.
// libstdc++ 15's __is_invocable_impl::_S_test defaults a parameter to it;
// pxx did not evaluate it, every _S_test (int) failed, and
// std::is_invocable_r<R, F, Args...> was false for any callable.
#include <stdio.h>
#include <type_traits>
struct B {}; struct D : B {};
int main () {
  auto l = [] (int a) { return a * 2; };
  printf ("%d %d %d %d %d %d | %d %d\n", (int) __reference_converts_from_temporary (const int &, int),
          (int) __reference_converts_from_temporary (const int &, int &),
          (int) __reference_converts_from_temporary (const long &, int &), (int) __reference_converts_from_temporary (int, int),
          (int) __reference_converts_from_temporary (const B &, D &), (int) __reference_constructs_from_temporary (int &&, long),
          (int) std::is_invocable_r<long, decltype (l) &, int>::value, (int) std::is_invocable_r<int *, decltype (l) &, int>::value);
}
