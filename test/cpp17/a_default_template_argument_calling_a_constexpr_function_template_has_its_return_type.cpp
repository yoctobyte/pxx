// A call in a default template argument is typed by its callee's return
// type: `bool Enabled = (Num <= max_value<long long> () / 10)` (fmt's
// count_fractional_digits). The call, untyped there, was taken as int, so
// LLONG_MAX / 10 "overflowed", the default did not fold, and the instance
// kept two of its four arguments: its initializer's N "was not declared",
// and in fmt's chrono.h libstdc++'s __static_gcd became its own base and
// the compiler overflowed its stack (fmt's chrono-test, unicode-test).
#include <cstdio>
#include <limits>
template <typename T> constexpr auto max_value () -> T { return (std::numeric_limits<T>::max) (); }
template <typename T> constexpr T plain_max () { return (std::numeric_limits<T>::max) (); }
constexpr unsigned umax () { return 0xffffffffu; }
template <long long Num, long long Den, int N = 0,
          bool Enabled = (N < 19) && (Num <= max_value<long long> () / 10)>
struct cfd { static constexpr int value = Num % Den == 0 ? N : cfd<Num * 10, Den, N + 1>::value; };
template <long long Num, long long Den, int N>
struct cfd<Num, Den, N, false> { static constexpr int value = (Num % Den == 0) ? N : 6; };
template <long Num, bool E = (Num <= plain_max<long> () / 10)> struct Y { static constexpr int v = E; };
template <unsigned U, unsigned W = umax () + U> struct Z { static constexpr unsigned v = W; };
int main () {
  std::printf ("%d %d %d %d %d %u %u\n", cfd<1, 1>::value, cfd<1, 1000>::value, cfd<1, 1000000000>::value,
               Y<1>::v, Y<(plain_max<long> () / 10 + 1)>::v, Z<1>::v, Z<5>::v);
}
