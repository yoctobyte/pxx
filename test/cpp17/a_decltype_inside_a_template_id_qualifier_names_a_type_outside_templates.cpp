// `std::iterator_traits<decltype (V)::iterator>::iterator_category` as a
// template argument outside any template: the qualifier counted as
// dependent (a decltype inside its template-id), so the member read as a
// value, "iterator_category is not a constant" (llvm STLExtrasTest.cpp)
#include <cstdio>
#include <iterator>
#include <list>
#include <type_traits>
#include <vector>
template <class X> struct W { using type = int; };
int main () {
  std::list<int> V;
  std::vector<int> U;
  constexpr bool a = std::is_convertible_v<std::iterator_traits<decltype(V)::iterator>::iterator_category, std::random_access_iterator_tag>;
  constexpr bool b = std::is_convertible_v<std::iterator_traits<decltype(U)::iterator>::iterator_category, std::random_access_iterator_tag>;
  constexpr bool c = std::is_same_v<W<decltype(V)::iterator>::type, int>;
  constexpr bool d = std::is_same_v<W<decltype(V) *>::type, int>;
  std::printf ("%d %d %d %d\n", a, b, c, d);
}
