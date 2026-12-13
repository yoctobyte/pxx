// 1. T deduced from a braced list for an initializer_list<T> parameter
//    ([temp.deduct.call]/1): std::max ({alignof (char), alignof (double)})
//    (LLVMSupport's AlignOf.h).
// 2. A call folded in a template argument, `md<C, T...> ()` under an
//    enclosing pack, whose own pack is followed by a defaulted parameter
//    (fmt's make_descriptor<Context, T...> () with
//    `size_t NUM_ARGS = sizeof... (T)`).
#include <algorithm>
#include <cstdio>
#include <initializer_list>
template <typename T> T sum (std::initializer_list<T> l) { T s = 0; for (T v : l) s += v; return s; }
template <typename C, typename... T, unsigned long N = sizeof... (T)>
constexpr unsigned long md () { return N <= 2 ? N * 10 : 99; }
template <int A, int B, unsigned long D> struct store { static const int v = A * 1000 + B * 100 + (int) D; };
template <typename C = int, typename... T, int N = int (sizeof... (T)), int M = 1, unsigned long D = md<C, T...> ()>
constexpr auto mfa (T &...) -> store<N, M, D> { return {}; }
template <typename... T> using va = store<int (sizeof... (T)), 1, md<int, T...> ()>;
int main () {
  int a = 0, b = 0, c = 0;
  printf ("%d %d %d %d\n", (int) std::max ({alignof (char), alignof (double)}), (int) sum ({1, 2, 3}), (int) std::min ({5L, 2L, 7L}),
          (int) sum ({1.5, 2.5}));
  printf ("%d %d %d %d\n", decltype (mfa (a, b))::v, decltype (mfa (a, b, c))::v, va<int>::v, va<>::v);
}
