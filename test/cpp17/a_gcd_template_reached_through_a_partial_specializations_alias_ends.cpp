#include <cstdio>
template <long N, long D = 1> struct R { static constexpr long num = N, den = D; typedef R<N, D> type; };
template <class T> struct isR { static constexpr bool value = false; };
template <long N, long D> struct isR<R<N, D>> { static constexpr bool value = true; };
template <long A, long B> struct G { static constexpr long value = B == 0 ? A : G<B, A % B>::value; };
template <long A> struct G<A, 0> { static constexpr long value = A; };
template <class Rep, class P> struct Dur { Rep r; };
template <class D1, class D2> struct CT;
template <class R1, class P1, class R2, class P2> struct CT<Dur<R1, P1>, Dur<R2, P2>> {
  using type = Dur<long, R<G<P1::num, P2::num>::value, 1>>;
};
int main() { typename CT<Dur<long, R<1, 1000>>, Dur<long, R<1>>>::type x{7}; std::printf("%d\n", (int)x.r); }
