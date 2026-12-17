// A decltype substituted while a partial specialization is being deduced
// keeps that deduction: its operand's declval<const T &> () deduces in the
// same slots, so the specialization's T came back as const T & and never
// matched. fmt's use_format_as was false through an alias (printf-test:
// an enum with format_as took the custom path).
#include <cstdio>
#include <type_traits>
#include <utility>
namespace lib {
template <typename T> using rcv = typename std::remove_cv<typename std::remove_reference<T>::type>::type;
template <bool B> using bc = std::integral_constant<bool, B>;
template <typename T> using fa_result = rcv<decltype (format_as (std::declval<const T &> ()))>;
template <typename T, typename Enable = std::true_type> struct use_fa : std::false_type {};
template <typename T> struct use_fa<T, bc<std::is_arithmetic<fa_result<T>>::value>> : std::true_type {};
template <typename T, typename U = typename std::remove_const<T>::type>
using use_fmt = bc<(std::is_class<T>::value || std::is_enum<T>::value) && !use_fa<T>::value>;
struct tag {};
struct value {
  int kind = 0;
  constexpr value (int x) : kind (100 + x) {}
  template <typename T, typename std::enable_if<use_fa<T>::value, int>::type = 0>
  constexpr value (const T &x) : value (format_as (x)) {}
  template <typename T, typename std::enable_if<use_fmt<T>::value, int>::type = 0>
  value (T &x) : value (x, tag ()) {}
  template <typename T> value (T &, tag) : kind (2) {}
};
}
enum test_enum { answer = 42 };
auto format_as (test_enum e) -> int { return e; }
int main () { const test_enum e = answer; test_enum f = answer; lib::value v (e), w (f); std::printf ("%d %d %d %d %d %d\n", v.kind, w.kind, (int) lib::use_fmt<const test_enum>::value, (int) lib::use_fmt<test_enum>::value, (int) lib::use_fa<const test_enum>::value, (int) lib::use_fa<test_enum>::value); }
