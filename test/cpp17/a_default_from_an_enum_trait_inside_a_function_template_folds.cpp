// Model<U, R, Has = HI<U, R>::Value> named inside a function template, the
// trait an enum over sizeof (check<R> (0)): the enumerator's value is the
// class instance's, not part of the body being instantiated, where check
// was looked up and "was not declared" (llvm PassManagerInternal.h:176,
// ResultHasInvalidateMethod as AnalysisResultModel's default argument).
#include <cstdio>
#include <type_traits>
#include <utility>
template <int N> struct rank : rank<N - 1> {};
template <> struct rank<0> {};
struct PA {}; struct IR {}; struct Inv {};
template <typename IRUnitT, typename ResultT> class HasInv {
  using EnabledType = char;
  struct DisabledType { char a, b; };
  template <typename T> struct Nonce { using Type = EnabledType; };
  template <typename T>
  static typename Nonce<decltype(std::declval<T>().invalidate(
      std::declval<IRUnitT &>(), std::declval<PA>()))>::Type check(rank<2>);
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
struct A { bool invalidate(IR &, const PA &) { return true; } };
struct B { int x; };
struct C { bool invalidate(IR &, const PA &, Inv &) { return true; } };
template <typename IRUnitT, typename ResultT, bool Has = HasInv<IRUnitT, ResultT>::Value>
struct Model { int has() { return Has; } };
template <typename R> int viaf() { Model<IR, R> m; return m.has(); }
int main() { std::printf("%d ", viaf<A>()); std::printf("%d %d %d\n", (int)HasInv<IR, A>::Value, (int)HasInv<IR, B>::Value, (int)HasInv<IR, C>::Value); }
