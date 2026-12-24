// &Checker<T>::invalidate with Checker : CheckerBase { int invalidate; }, T,
// T having an invalidate member too: ambiguous, so the overload taking it
// drops out (llvm PassManagerInternal.h's ResultHasInvalidateMethod). The
// first base's member was taken: no result type had an invalidate.
#include <cstdio>
#include <type_traits>
template <int N> struct rank : rank<N - 1> {};
template <> struct rank<0> {};
template <typename ResultT> class HasInv {
  using EnabledType = char;
  struct DisabledType { char a, b; };
  template <typename T, typename U> static DisabledType NonceFunction(T U::*);
  struct CheckerBase { int invalidate; };
  template <typename T> struct Checker : CheckerBase, std::remove_cv_t<T> {};
  template <typename T>
  static decltype(NonceFunction(&Checker<T>::invalidate)) check(rank<1>);
  template <typename T>
  static EnabledType check(rank<0>);
public:
  enum { Value = sizeof(check<ResultT>(rank<2>())) == sizeof(EnabledType) };
};
struct A { bool invalidate(int) { return true; } };
struct B { int x; };
int main() { std::printf("%d %d\n", (int)HasInv<A>::Value, (int)HasInv<B>::Value); }
