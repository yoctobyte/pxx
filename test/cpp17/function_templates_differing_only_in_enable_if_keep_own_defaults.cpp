// Two function template definitions with the same parameters that differ
// only in the template head (an enable_if condition) are two templates, not
// one declared again. pxx carried the default arguments of one to the
// other: fmt's bool write (OutputIt, T, const format_specs & = {},
// locale_ref = {}) gave them to the integral write (OutputIt, T,
// const format_specs &, locale_ref), which then tied with write (OutputIt, T)
// and fmt's format.cc did not compile. A declaration and its definition
// still share their defaults.
#include <cstdio>
#include <type_traits>

template <bool B, class T = void> using enable_if_t = typename std::enable_if<B, T>::type;
#define EIF(...) enable_if_t<(__VA_ARGS__), int> = 0

struct specs { int width = 0; };
struct locref {};

template <typename Char, typename It, typename T, EIF(std::is_integral<T>::value && !std::is_same<T, bool>::value)>
It write(It out, T v, const specs &s, locref) { std::printf("int4 %d %d\n", (int)v, s.width); return out; }

template <typename Char, typename It, typename T, EIF(std::is_integral<T>::value && !std::is_same<T, bool>::value)>
It write(It out, T v) { std::printf("int2 %d\n", (int)v); return out; }

template <typename Char, typename It, typename T, EIF(std::is_same<T, bool>::value)>
It write(It out, T v, const specs &s = {}, locref = {}) { std::printf("bool %d %d\n", (int)v, s.width); return out; }

// declared with a default, then defined without one: one template
template <typename T> int scaled(T v, int by = 3);
template <typename T> int scaled(T v, int by) { return (int)v * by; }

int main() {
  int *o = nullptr;
  write<char>(o, 42);
  write<char>(o, 7, specs{5}, locref{});
  write<char>(o, true);
  write<char>(o, false, specs{2});
  std::printf("scaled %d %d\n", scaled(4), scaled(4, 5));
  return 0;
}
