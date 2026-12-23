// `std::iterator_traits<decltype (V)::iterator>::iterator_category` as a
// template argument outside any template: the qualifier counted as
// dependent (a decltype inside its template-id), so the member read as a
// value, "iterator_category is not a constant" (llvm STLExtrasTest.cpp).
// In a condition the parser resolves it from its own scope (a local was
// "not declared"), and an `auto` local not yet deduced is left to sema
// (gtest's EXPECT_TRUE over decltype (IdentityLambda (...))).
#include <cstdio>
#include <iterator>
#include <limits>
#include <list>
#include <type_traits>
#include <vector>
template <class X> struct W { using type = int; };
// a decltype using `this` is the member function's, left to sema (cmake's
// cmQtAutoGenInitializer: "`this` outside a member function")
struct M {
  struct T { unsigned Parallel = 0; } AT;
  int f ();
  // ...in a body written in the class too, naming a member declared later
  int g () { return (int) sizeof (W<decltype (AT)>::type) + (int) sizeof (decltype (later)); }
  long later = 0;
};
int M::f () {
  { using PT = decltype (this->AT.Parallel); return (int) (std::numeric_limits<PT>::max () > 70000u) + (int) sizeof (W<decltype (AT)>::type) + (int) sizeof (W<decltype (this->AT)>::type); }
}
int main () {
  std::list<int> V;
  std::vector<int> U;
  constexpr bool a = std::is_convertible_v<std::iterator_traits<decltype(V)::iterator>::iterator_category, std::random_access_iterator_tag>;
  constexpr bool b = std::is_convertible_v<std::iterator_traits<decltype(U)::iterator>::iterator_category, std::random_access_iterator_tag>;
  constexpr bool c = std::is_same_v<W<decltype(V)::iterator>::type, int>;
  constexpr bool d = std::is_same_v<W<decltype(V) *>::type, int>;
  auto Id = [](auto x) { return x; };
  auto n = 3;
  int e = 0;
  if (std::is_same<decltype(Id(Id)), decltype(Id)>::value) e += 1;
  if (std::is_same<decltype(n), int>::value) e += 2;
  while (std::is_same<std::iterator_traits<decltype(V)::iterator>::iterator_category, std::bidirectional_iterator_tag>::value) { e += 4; break; }
  M m;
  std::printf ("%d %d %d %d %d %d\n", a, b, c, d, e, m.f () * 100 + m.g ());
}
