// std::string_view members as template arguments: the argument is analysed
// before it is folded, memchr and memcmp are evaluated, and a static member
// named by another one's initializer (__int_traits' __min) has the type its
// class's arguments give it. `==` folded to 0
#include <cstdio>
#include <iterator>
#include <string_view>
template <long N> struct I { static constexpr long v = N; };
using sv = std::string_view;
constexpr bool eq (sv x, sv y) { return x == y; }
constexpr int cmp (sv x, sv y) { return x.compare (y); }
constexpr long diff (sv x, sv y) { int r = x.compare (y); return r * 10L + 7; }
constexpr int a[] = { 1, 2, 3 };
template <typename T> struct lim {
  static const T big = (T) 100;
  static const T small = -big - 1;
};
template <typename T> constexpr T low (T x) { using L = lim<T>; return x < L::small ? L::small : x; }
int main ()
{
  printf ("%ld %ld %ld\n", I<(sv ("abcdef").find ("de"))>::v, I<(sv ("abcdef").find ('c'))>::v, I<(sv ("abc").size ())>::v);
  printf ("%ld %ld %ld\n", I<eq ("abc", "abc")>::v, I<eq ("abc", "abd")>::v, I<(sv ("abc") == "abc")>::v);
  printf ("%ld %d %d\n", I<diff ("abc", "abc")>::v, I<(cmp ("abc", "abd") < 0)>::v != 0, I<(cmp ("b", "a") > 0)>::v != 0);
  printf ("%ld %ld\n", I<(*std::rbegin (a))>::v, I<low (-500)>::v);
}
