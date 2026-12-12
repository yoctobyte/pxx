// Member templates of a class template named through a concrete
// specialization, and a default template argument calling the class's own
// constexpr function: std::chrono::duration's __is_harmonic is both
// (`__divide<_Period2, _Period>` with `__gcd1 = _S_gcd (_R1::num, _R2::num)`),
// and milliseconds (seconds (3)) recursed in the compiler without end.
//  - `A<X>::h<Y>` / `A<X>::in<Y>` found in the primary's scope lost A's
//    arguments: P::den read 0 silently, or "a dependent name outside a
//    template instantiation";
//  - an alias naming another member alias with the class's parameter
//    (`dv<P2, P>`) read the primary's member;
//  - a constexpr body sema never analysed (the class's static member called
//    from a default template argument) could not assign its parameters or
//    read a block's local: the default folded to 0.
#include <chrono>
#include <cstdio>
#include <ratio>

template <long N, long D> struct rr { static constexpr long num = N, den = D; };
template <class P> struct A {
  static constexpr long gcd (long m, long n) { do { long r = m % n; m = n; n = r; } while (n != 0); return m; }
  template <class R1, class R2> using dv = rr<R1::num, R2::den>;
  template <class P2> using h1 = dv<P2, P>;
  template <class P2> using h2 = rr<P2::num, P::den>;
  template <class P2> struct in { static constexpr long den = P2::num * 10 + P::den; using t = rr<P::den, 1>; };
  template <class R1, class R2, long g1 = gcd (R1::num, R2::num)> using d1 = std::ratio<g1, R2::den>;
  template <class R1, class R2, long g1 = gcd (R1::num, R2::num)> using d2 = std::ratio<R1::num / g1, R2::den>;
};
using X = A<rr<1, 7>>::h2<rr<2, 1>>;

int main () {
  A<rr<1, 7>>::h2<rr<2, 1>> v;
  printf ("%ld %ld %ld %ld %ld %ld | %ld %ld %ld\n", A<rr<1, 7>>::h1<rr<2, 1>>::den, A<rr<1, 7>>::h2<rr<2, 1>>::den,
          A<rr<1, 7>>::in<rr<2, 1>>::den, A<rr<1, 7>>::in<rr<2, 1>>::t::num, X::den, (long) v.den,
          (long) A<rr<1, 1>>::d1<std::ratio<4>, std::ratio<6, 1000>>::num,
          (long) A<rr<1, 1>>::d2<std::ratio<2>, std::milli>::den, (long) A<rr<1, 1>>::gcd (12, 18));
  std::chrono::milliseconds ms (std::chrono::seconds (3));
  std::chrono::seconds s = std::chrono::duration_cast<std::chrono::seconds> (ms);
  printf ("%lld %lld\n", (long long) ms.count (), (long long) s.count ());
  return 0;
}
