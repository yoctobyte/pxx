// a template argument computed from a static member of a dependent class,
// R::den * 60, is folded in the member's type: pxx took the unresolved
// name as int, so 1000000000 * 60 overflowed, the argument was not a
// constant and came out 0. std::ratio_divide<std::nano, std::ratio<60>>
// (duration_cast<minutes> of a steady_clock duration) became ratio<1, 0>,
// and a later system_clock::to_time_t divided by zero (cmake's cmXMLWriter
// time elements, ctest's configure/coverage/update handlers).
#include <chrono>
#include <cstdio>
#include <ctime>
#include <ratio>
namespace dr {
typedef long im;
template <im P, im Q> struct gcd : gcd<Q, P % Q> {};
template <im P> struct gcd<P, 0> { static constexpr im value = P; };
template <im N, im D> struct ratio { static constexpr im den = D / gcd<N, D>::value; };
template <class R> struct X {
  typedef ratio<1, R::den * 60> type;
  static constexpr im wide = R::den * 4 + 1;
};
struct N { static constexpr im den = 1000000000; };
}
int main ()
{
  std::printf ("%ld %ld %ld\n", dr::X<dr::N>::type::den, dr::X<dr::N>::wide, dr::gcd<1, 60000000000>::value);
  typedef std::ratio_divide<std::nano, std::ratio<60>> a;
  typedef std::ratio_divide<std::nano, std::ratio<1>> b;
  std::printf ("%ld %ld %ld %ld\n", (long)a::num, (long)a::den, (long)b::num, (long)b::den);
  auto s = std::chrono::steady_clock::now ();
  auto m = std::chrono::duration_cast<std::chrono::minutes> (std::chrono::steady_clock::now () - s).count ();
  std::time_t t = std::chrono::system_clock::to_time_t (std::chrono::system_clock::now ());
  std::printf ("%ld %d\n", (long)m, t > 0);
  return 0;
}
