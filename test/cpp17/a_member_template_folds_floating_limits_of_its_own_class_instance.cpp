// A constant expression comparing floating values that constexpr calls
// return (numeric_limits<T>::max (), called parenthesized), inside a class
// template instance's member template: the instance's own member template
// is called, under that instance's arguments (nlohmann's binary_reader
// may_overflow_number_float<NumberType> () in a template argument).
#include <cstdint>
#include <cstdio>
#include <limits>
#include <type_traits>
constexpr float three() { return 3.0f; }
template <class F> struct rd {
  using number_float_t = F;
  int got = -1;
  template <class N> void run() { got = 0; set(std::integral_constant<bool, may_overflow<N>()>{}); }
  template <class N> static constexpr bool may_overflow() noexcept {
    return static_cast<long double>((std::numeric_limits<number_float_t>::max)()) < static_cast<long double>((std::numeric_limits<N>::max)());
  }
  void set(std::true_type) noexcept { got = 1; }
  void set(std::false_type) const noexcept {}
};
int main() {
  rd<float> a; a.run<double>();
  rd<double> b; b.run<float>();
  rd<double> c; c.run<std::uint64_t>();
  rd<float> e; e.run<float>();
  std::printf("%d %d %d %d\n", a.got, b.got, c.got, e.got);
  std::printf("%d %d %d\n", (int)std::integral_constant<bool, (static_cast<long double>(three()) < 4.0L)>::value,
              (int)std::integral_constant<bool, rd<float>::may_overflow<double>()>::value,
              (int)std::integral_constant<bool, (static_cast<long double>((std::numeric_limits<double>::max)()) < static_cast<long double>((std::numeric_limits<unsigned long>::max)()))>::value);
  return 0;
}
