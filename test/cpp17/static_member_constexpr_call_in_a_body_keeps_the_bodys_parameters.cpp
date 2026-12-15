// a static data member whose initializer calls a constexpr function
// template, folded inside a function template's body being instantiated
// (a local `using c = std::integral_constant<bool, can<I>::value>`), does
// not lose that body's names: instantiating sup<I> () for the
// initializer reused the body's clone maps, and the next statement's
// parameter `a` was undeclared (std::forward<I> (a) had no viable
// function). nlohmann/json's basic_json::parse_impl, `using contiguous =
// std::integral_constant<bool, can_parse_contiguous<...>::value>;` before
// `parser (std::forward<InputAdapterType> (adapter), ...)`.
#include <cstdio>
#include <type_traits>
#include <utility>
namespace sb {
template <class K> constexpr bool sup () { return K::flag; }
template <class K> struct can { static constexpr bool value = sup<K> (); };
struct A { static constexpr bool flag = true; int v = 5; };
template <class I> int take (I a) { return a.v; }
template <class I> int run (I &&a)
{
  using c = std::integral_constant<bool, can<typename std::decay<I>::type>::value>;
  return take (std::forward<I> (a)) + c::value;
}
template <class I> int run2 (I &&a)
{
  using c = std::integral_constant<bool, can<A>::value>;
  return static_cast<I &&> (a).v * 10 + c::value;
}
}
int main ()
{
  std::printf ("%d %d\n", sb::run (sb::A {}), sb::run2 (sb::A {}));
}
