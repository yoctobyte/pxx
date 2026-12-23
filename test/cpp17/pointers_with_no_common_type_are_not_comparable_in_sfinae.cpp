// [expr.eq]: two pointers compare only with a composite pointer type. A
// detection trait over `a != b` (nlohmann json's can_compare_ne, which picks
// its iterator+sentinel parse overload) must see const char * vs a lambda,
// or int * vs long *, as not comparable; pxx took any two pointers, so
// json::parse (text, callback) chose the sentinel overload and dropped the
// callback.
#include <cstdio>
#include <functional>
#include <type_traits>
#include <utility>

template <typename...> using void_t = void;
template <typename A, typename B, typename = void> struct ne : std::false_type {};
template <typename A, typename B>
struct ne<A, B, void_t<decltype (std::declval<A> () != std::declval<B> ())>> : std::true_type {};

struct S {};
struct Base {};
struct Derived : Base {};

struct J {
  template <typename T>
  static int parse (T &&, std::function<bool (int)> cb = nullptr) { return cb ? 1 : 2; }
  template <typename I, typename E = I, typename std::enable_if<ne<I, E>::value, int>::type = 0>
  static int parse (I, E, std::function<bool (int)> = nullptr) { return 3; }
};

int main () {
  auto l = [] (int) { return true; };
  using L = decltype (l);
  std::printf ("%d %d %d %d %d %d %d %d\n", (int) ne<const char *, L>::value,
               (int) ne<const char *, bool (*) (int)>::value, (int) ne<const char *, const char *>::value,
               (int) ne<const char *, S>::value, (int) ne<int *, long *>::value,
               (int) ne<const char *, void *>::value, (int) ne<char *, const char *>::value,
               (int) ne<Derived *, Base *>::value);
  std::printf ("%d %d %d\n", J::parse ("x", l), J::parse ("x"), J::parse ((const char *) 0, (const char *) 0));
  return 0;
}
