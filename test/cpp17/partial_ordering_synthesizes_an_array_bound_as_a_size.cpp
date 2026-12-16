// Partial ordering of class template specializations synthesizes a unique
// value for each value parameter ([temp.class.order]). pxx's was negative,
// and as an array bound (int[N]) a negative bound reads as an expression,
// so int[N] matched no `T[N]`: neither specialization below was more
// specialized and the primary was taken. std::extent<int[4][5], 1> then
// had no `value` (reported by frank, from an LLVM unit test).
#include <cstdio>
#include <type_traits>
namespace pa {
template <class T> struct ex { static const int value = 0; };
template <class T, int N> struct ex<T[N]> { static const int value = 100 + N; };
template <int N> struct ex<int[N]> { static const int value = N; };

template <class T, unsigned U> struct ey : std::integral_constant<int, 0> {};
template <class T, unsigned U, int N> struct ey<T[N], U> : ey<T, U - 1>::type {};
template <class T, int N> struct ey<T[N], 0> : std::integral_constant<int, N> {};

int run () {
  std::printf ("%d %d\n", (int) ex<int[5]>::value, (int) ex<char[5]>::value);
  std::printf ("%d %d\n", (int) ey<int[4][5], 0>::value, (int) ey<int[4][5], 1>::value);
  std::printf ("%d %d %d\n", (int) std::extent<int[4][5], 1>::value, (int) std::extent<int[4][5][6], 2>::value,
               (int) std::extent<int[][7], 1>::value);
  return 0;
}
}
int main () { return pa::run (); }
