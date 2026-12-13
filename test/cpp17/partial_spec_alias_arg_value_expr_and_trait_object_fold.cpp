// Partial-specialization matching and folding gaps fmt met
// (is_back_insert_iterator, and the copy<T> overloads chosen by
// FMT_ENABLE_IF(is_back_insert_iterator<OutputIt>() && ...)):
// 1. a spec argument written through an alias template (std::true_type)
//    against the same instance;
// 2. a spec value argument that is an expression of the parameters (a
//    non-deduced context, checked by back-substitution);
// 3. Trait () of a class deriving from integral_constant, folded as an
//    integer in a template argument.
#include <cstdio>
#include <iterator>
#include <string>
#include <type_traits>
template <bool B> using bc = std::integral_constant<bool, B>;
template <typename It, typename E = std::true_type> struct G : std::false_type {};
template <typename It> struct G<It, std::true_type> : std::true_type {};
template <typename It, typename E = std::true_type> struct B : std::false_type {};
template <typename It> struct B<It, std::integral_constant<bool, sizeof (It) == 4>> : std::true_type {};
template <typename It, typename E = std::true_type> struct C : std::false_type {};
template <typename It> struct C<It, bc<std::is_same<typename It::container_type, std::string>::value>> : std::true_type {};
template <typename T> struct isp : std::false_type {};
template <typename T> struct isp<T *> : std::true_type {};
#define EIF(...) typename std::enable_if<(__VA_ARGS__), int>::type = 0
template <typename T, EIF (isp<T> () && sizeof (T) == 8)> int pick (T) { return 1; }
template <typename T, EIF (!isp<T> () || !(sizeof (T) == 8))> int pick (T) { return 2; }
template <bool V> struct W { static const int v = V ? 7 : 8; };
using BI = std::back_insert_iterator<std::string>;
int main () {
  int x = 0;
  printf ("%d %d %d %d %d %d\n", (int) G<int>::value, (int) G<int, std::false_type>::value, (int) B<int>::value, (int) B<char>::value,
          (int) C<BI>::value, (int) C<char *>::value);
  printf ("%d %d %d %d\n", pick (&x), pick (x), W<(isp<int *> ())>::v, W<(!isp<int> () && true)>::v);
}
