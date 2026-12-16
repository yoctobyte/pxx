// `R (T::*) (A...) noexcept (N)` with N a bool template parameter (libstdc++'s
// __function_guide_helper, behind std::function's deduction guide): the
// operand was skipped, N was never deduced, and no partial specialization
// matched, so `std::function h = [k] (int) mutable {...}` was "no
// conversion from __lambda for a builtin operator". N is now deduced from
// whether the argument is noexcept, and substituted back. Also
// `&decltype (s)::m` outside a template is a pointer to member, and
// `(decltype (s)::*)` a member pointer declarator.
#include <cstdio>
#include <functional>
#include <type_traits>
template <class T> struct H { static const int k = 0; };
template <class R, class T, bool N, class... A> struct H<R (T::*) (A...) noexcept (N)> { static const int k = 1 + N; using r = R; };
template <class R, class T, bool N, class... A> struct H<R (T::*) (A...) const noexcept (N)> { static const int k = 3 + N; };
template <bool N> struct F { using type = void (int) noexcept (N); };
struct M { long f (int x) { return x; } int g (int) noexcept { return 0; } int h (int) const { return 0; } int i (int) const noexcept { return 0; } };
struct S { int operator() (int) const { return 0; } int m (int) { return 1; } };
int g (int a, int b) { return a - b; }
int main () {
  std::printf ("%d %d %d %d %d\n", H<long (M::*) (int)>::k, H<decltype (&M::f)>::k, H<decltype (&M::g)>::k, H<decltype (&M::h)>::k, H<decltype (&M::i)>::k);
  std::printf ("%d %d %d\n", (int) std::is_same<H<long (M::*) (int)>::r, long>::value, (int) std::is_same<F<true>::type, void (int) noexcept>::value,
               (int) std::is_same<F<false>::type, void (int)>::value);
  S s;
  using P = decltype (&decltype (s)::operator());
  using Q = decltype (&decltype (s)::m);
  std::printf ("%d %d %d\n", (int) std::is_same<P, int (S::*) (int) const>::value, (int) std::is_same<Q, int (S::*) (int)>::value, H<P>::k);
  std::function f = [] (int x) { return x * 2; };
  int k = 5;
  std::function h = [k] (int x) mutable { return x + k++; };
  std::function p = g;
  int a = h (1);
  std::printf ("%d %d %d %d\n", f (4), a, h (1), p (9, 2));
}
