// Two hidden friend templates with the same parameters whose SFINAE
// return types differ are two templates: the second was taken for a
// redeclaration of the first, and only the first was a candidate.
#include <cstdio>
#include <type_traits>
struct Q {
  template <typename U> friend std::enable_if_t<!std::is_signed_v<U>, int> neg(const Q &, U) { return 2; }
  template <typename U> friend std::enable_if_t<sizeof(U) == 8, int> neg(const Q &, U) { return 1; }
};
template <typename V> struct P {
  template <typename U = V> friend std::enable_if_t<!std::is_signed_v<U>, int> sg(const P &) { return 4; }
  template <typename U = V> friend std::enable_if_t<std::is_signed_v<U>, int> sg(const P &) { return 3; }
};
int main() {
  Q a; P<unsigned> u; P<int> s;
  std::printf("%d %d %d %d\n", neg(a, 1u), neg(a, 1L), sg(u), sg(s));
}
