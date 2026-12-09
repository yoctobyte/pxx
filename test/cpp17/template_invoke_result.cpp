// libstdc++'s invoke_result machinery, equal to g++: __result_of_impl's
// member alias `decltype(_S_test<_Functor, _ArgTypes...>(0))` forwards a
// class pack as explicit arguments (written where an expression could
// stand), and _S_test's return type expands declval<_Args>()...
#include <stdio.h>
#include <type_traits>
template<class T> T&& dv();
struct F { int operator()(int x) const { return x; } };
struct G { double operator()(int, char) { return 1.0; } };
template<class T> struct succ { typedef T type; };
struct fail { };
struct other {
  template<class Fn, class... A> static succ<decltype(dv<Fn>()(dv<A>()...))> S(int);
  template<class...> static fail S(...);
};
template<class Fn, class... A> struct P : private other { using type = decltype(S<Fn, A...>(0)); };
template<class X> struct size_of_type { static const int value = (int)sizeof(typename X::type); };
int main() {
  printf("%d %d\n", size_of_type<P<F&, int>::type>::value, size_of_type<P<G&, int, char>::type>::value);
  printf("%d %d %d\n", (int)std::is_invocable<F, int>::value, (int)std::is_invocable<F, int, int>::value,
         (int)std::is_same<std::invoke_result_t<F&, int>, int>::value);
  printf("%d\n", (int)std::is_same<std::invoke_result_t<G&, int, char>, double>::value);
  return 0;
}
