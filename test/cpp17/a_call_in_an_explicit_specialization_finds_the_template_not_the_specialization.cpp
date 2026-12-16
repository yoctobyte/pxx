// An explicit specialization of a function template is never found by name;
// its template is. In its own body, `write_big (out, n, double (value))`
// (fmt's float specialization of write_big) found the float specialization
// alone, in the `template <>` scope, and had no viable function.
#include <cstdio>
#include <cstddef>
namespace z {
enum class format { sci = 1, fix = 2 };
template <typename F> size_t wb (char *out, size_t n, F value, format fmt) noexcept;
template <> size_t wb (char *out, size_t n, double value, format fmt) noexcept;
template <>
inline size_t wb (char *out, size_t n, float value, format fmt) noexcept {
  return wb (out, n, double (value), fmt) + 100;
}
template <> size_t wb (char *out, size_t n, double value, format fmt) noexcept {
  return (size_t) value + n + (size_t) fmt;
}
template <typename T> int g (T v) { return (int) v; }
template <> int g (long v) { return g ((int) v) * 2 + g<short> (1); }
}
int main () {
  char b[8];
  std::printf ("%d %d %d\n", (int) z::wb (b, 8, 2.5f, z::format::fix), (int) z::wb (b, 1, 4.0, z::format::sci), z::g (5L));
}
