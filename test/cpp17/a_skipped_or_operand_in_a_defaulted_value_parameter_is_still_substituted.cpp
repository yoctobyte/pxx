// enable_if_t<true || is_convertible<decltype (declval<C> () (declval<OS &> ())), void>::value> *
// as a defaulted template parameter: the skipped operand is still substituted,
// and a call on an array reference makes the template not viable (g++).
#include <cstdio>
#include <type_traits>
#include <utility>
struct OS {};
struct Fn { void operator() (OS &) {} };
template <typename C, std::enable_if_t<std::is_void<void>::value ||
          std::is_convertible<decltype (std::declval<C> () (std::declval<OS &> ())), void>::value> * = nullptr>
int t2 (int) { return 1; }
template <typename C> int t2 (...) { return 0; }
template <typename C, typename = decltype (std::declval<C> () (std::declval<OS &> ()))> int d1 (int) { return 1; }
template <typename C> int d1 (...) { return 0; }
int main () { std::printf ("%d %d %d %d\n", t2<const char (&)[2]> (0), t2<Fn> (0), d1<const char (&)[2]> (0), d1<Fn> (0)); }
