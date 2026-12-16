// A fold expression in a template argument, under the deduced pack:
// `I<(std::is_same_v<T, U> && ...)>`, `I<(sizeof (U) + ...)>`, and
// std::array's deduction guide `array<enable_if_t<(is_same_v<_Tp, _Up> &&
// ...), _Tp>, 1 + sizeof...(_Up)>`. The constant evaluator had no fold:
// the argument stayed an expression and read as 0, so `std::array a {1,
// 2, 3}` was "too many initializers" and f2 (1, 2) chose the false branch.
#include <array>
#include <cstdio>
#include <type_traits>
template <int V> struct I { static const int v = V; };
template <class T, class... U> int f1 (T, U...) { return I<(std::is_same<T, U>::value && ...)>::v; }
template <class T, class... U> int f2 (T, U...) { return I<(std::is_same_v<T, U> && ...)>::v; }
template <class... U> int f3 (U...) { return I<(sizeof (U) + ...)>::v; }
template <class T, class... U> int f4 (T, U...) { return (std::is_same_v<T, U> && ...); }
template <class T, class... U> int f5 (T, U...) { constexpr bool b = (std::is_same_v<T, U> && ...); return I<b>::v; }
int main () {
  std::array a {1, 2, 3}; auto b = std::array {1L, 2L};
  std::printf ("%d %d %d %d %d %d %d %zu %ld\n", f1 (1, 2), f2 (1, 2), f2 (1, 2.0), f3 (1, 'c', 2.0), f4 (1, 2), f5 (1, 2), (int) a.size () + a[2], b.size (), b[1]);
}
