// `S<int>::type::value` with type = std::true_type (an alias that names
// integral_constant<bool, true>) in a template with a defaulted
// parameter: value is looked up in the class the alias names. pxx kept
// S<int> as the qualifier and looked value up there: "not declared"
// (libstdc++'s __is_invocable_impl<R, Ret, false, __void_t<...>>::type).
#include <stdio.h>
#include <type_traits>
template <typename R, typename = void> struct S { using type = std::true_type; };
template <typename R, typename = void> struct P : std::false_type {};
template <typename R> struct P<R, std::void_t<typename R::type>> { using type = std::true_type; };
struct HasT { using type = int; };
int main () { printf ("%d %d\n", (int) S<int>::type::value, (int) P<HasT>::type::value); }
