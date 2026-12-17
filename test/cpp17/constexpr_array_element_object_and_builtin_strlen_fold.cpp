// A member function call on an element of a constexpr array of objects
// folds (`Refs[0].size ()`), and __builtin_strlen of a string literal
// passed through a constexpr function folds. The shape of llvm
// StringRefTest's `constexpr StringRef StringRefs[] = {"Foo", "Bar"}` with
// integral_constant<size_t, StringRefs[0].size ()> (StringRef's
// constructor computes Length with __builtin_strlen).
#include <cstdio>
#include <cstddef>
#include <type_traits>
struct SR {
  const char *Data = nullptr; size_t Length = 0;
  static constexpr size_t strLen(const char *s) { return __builtin_strlen(s); }
  constexpr SR(const char *s) : Data(s), Length(s ? strLen(s) : 0) {}
  template <size_t N> constexpr SR(const char (&s)[N], int) : Data(s), Length(N - 1) {}
  constexpr size_t size() const { return Length; }
  constexpr bool empty() const { return Length == 0; }
};
struct SL : SR { template <size_t N> constexpr SL(const char (&s)[N]) : SR(s, 0) {} };
constexpr unsigned long sl(const char *s) { return s ? __builtin_strlen(s) : 0; }
int main() {
  constexpr SR Refs[] = {"Foo", "Barry"};
  constexpr SL Lits[] = {"Foo", ""};
  std::printf("%lu\n", std::integral_constant<unsigned long, sl("abcd")>::value);
  std::printf("%zu %zu %d | %zu %d %d\n", std::integral_constant<size_t, Refs[0].size()>::value,
              std::integral_constant<size_t, Refs[1].size()>::value, (int)std::integral_constant<bool, Refs[0].empty()>::value,
              std::integral_constant<size_t, Lits[0].size()>::value, (int)std::integral_constant<bool, Lits[0].empty()>::value,
              (int)std::integral_constant<bool, Lits[1].empty()>::value);
}
