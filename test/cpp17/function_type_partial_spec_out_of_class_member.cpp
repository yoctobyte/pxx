// googletest 1.15's gmock-spec-builders.h: `template <typename R, typename...
// Args> R FunctionMocker<R (Args...)>::InvokeWith (ArgumentTuple &&args)`.
// The qualifier's arguments were matched against the partial
// specializations without a function-type rule, so it named the primary:
// ArgumentTuple was unknown and an out-of-class member was left undefined.
#include <tuple>
#include <stdio.h>
template <class F> class FM;
template <class R, class... A> class FM<R(A...)> {
 public:
  using AT = std::tuple<A...>;
  R Inv(AT &&args);
  R Inv2(int k);
};
template <class R, class... A> R FM<R(A...)>::Inv(AT &&args) { return (R) std::tuple_size<AT>::value + std::get<0>(args); }
template <class R, class... A> R FM<R(A...)>::Inv2(int k) { return (R) k; }
template <class R, class X> class FM<R (X) const> {};
template <class R, class X> class FX;
template <class R, class X> class FX<R (*) (X), X> { public: using AT = X; R Inv (AT a); };
template <class R, class X> R FX<R (*) (X), X>::Inv (AT a) { return (R) a * 3; }
int main () {
  FM<int (int, char)> f;
  FX<long (*) (int), int> x;
  printf ("%d %d %ld\n", f.Inv (std::make_tuple (5, 'c')), f.Inv2 (7), x.Inv (4));
}
