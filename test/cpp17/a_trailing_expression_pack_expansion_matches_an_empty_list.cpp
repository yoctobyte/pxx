// A function template parameter integer_sequence<bool, (Is >= 0)...>, with
// Is deduced from another parameter: the expansion of an expression deduces
// nothing ([temp.deduct.type]/5.3) and matches what is left of the
// argument's list, nothing included. With Is empty pxx failed the match, and
// fmt's is_tuple_formattable_<std::tuple<>> took the false_type overload:
// formatting std::tuple<> used the deleted primary formatter.
#include <cstdio>
#include <tuple>
#include <type_traits>
#include <utility>

template <std::size_t... Is>
auto all_true (std::index_sequence<Is...>, std::integer_sequence<bool, (Is >= 0)...>) -> std::true_type;
auto all_true (...) -> std::false_type;

template <std::size_t... Is>
auto shifted (std::index_sequence<Is...>, std::integer_sequence<std::size_t, (Is + 1)...>) -> std::true_type;
auto shifted (...) -> std::false_type;

template <typename T> struct all_formattable {
  template <std::size_t... Is>
  static auto check (std::index_sequence<Is...>)
      -> decltype (all_true (std::index_sequence<Is...> {},
                             std::integer_sequence<bool, (std::is_integral<std::tuple_element_t<Is, T>>::value)...> {}));
  static constexpr bool value = decltype (check (std::make_index_sequence<std::tuple_size<T>::value> {}))::value;
};

int main () {
  std::printf ("%d %d %d\n", (int) decltype (all_true (std::index_sequence<> {}, std::integer_sequence<bool> {}))::value,
               (int) decltype (all_true (std::index_sequence<0, 1> {}, std::integer_sequence<bool, true, true> {}))::value,
               (int) decltype (all_true (std::index_sequence<0, 1> {}, std::integer_sequence<bool, true, false> {}))::value);
  std::printf ("%d %d %d\n", (int) decltype (shifted (std::index_sequence<> {}, std::integer_sequence<std::size_t> {}))::value,
               (int) decltype (shifted (std::index_sequence<4> {}, std::integer_sequence<std::size_t, 5> {}))::value,
               (int) decltype (shifted (std::index_sequence<4> {}, std::integer_sequence<std::size_t, 4> {}))::value);
  std::printf ("%d %d %d\n", (int) all_formattable<std::tuple<>>::value, (int) all_formattable<std::tuple<int, char>>::value,
               (int) all_formattable<std::tuple<int, double>>::value);
  return 0;
}
