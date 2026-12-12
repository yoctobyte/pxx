// A typedef of an alias template's specialization, concrete arguments, as a
// qualifier: `using R = ratio_divide<P, Q>; R::den`. An alias has no scope of
// its own, and pxx said "`R` is not a namespace or class". std::chrono's
// __is_harmonic is such an alias use, so copying a milliseconds failed in
// its converting constructor's constraint, and
// milliseconds (seconds (3)) recursed in the compiler without end.
// The qualifier is resolved by sema now; a member type through it declares
// (`G::type x = ...;`) and casts (`G::type (5)`) as through the class.
#include <chrono>
#include <cstdio>
#include <ratio>

template <long N, long D = 1> struct rat { static constexpr long num = N, den = D; };
template <class A, class B> struct mul {
  typedef rat<A::num * B::num, A::den * B::den> type;
  typedef long value_type;
};
template <class A, class B> using mul_t = typename mul<A, B>::type;
template <class A, class B> using mul_self = mul<A, B>;
using milli = rat<1, 1000>;
using G = mul_t<milli, rat<3>>;
using H = mul_self<milli, rat<3>>;

int main () {
  using L = mul_t<milli, rat<1>>;
  typedef std::ratio_divide<std::milli, std::ratio<1>> R;
  H::value_type x = 41;
  H::value_type y = H::value_type (1);
  H::type z;
  std::chrono::milliseconds ms (5);
  std::chrono::milliseconds m2 (ms);
  std::chrono::milliseconds m3 (std::chrono::seconds (3));
  std::chrono::microseconds us = m3;
  printf ("%ld %ld %ld | %lld %lld | %ld %ld | %lld %lld %lld\n", G::num, G::den, L::den,
          (long long) R::num, (long long) R::den, x + y, (long) z.den,
          (long long) m2.count (), (long long) m3.count (), (long long) us.count ());
  return 0;
}
