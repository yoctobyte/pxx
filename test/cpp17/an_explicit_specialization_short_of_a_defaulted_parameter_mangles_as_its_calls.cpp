// An explicit specialization of a function template written short of a
// defaulted parameter, a literal among its arguments: mangled with the
// literal typed and the default completed, as its calls are. fmt printf.h's
// `template <> auto find<false, char> (...)` read an untyped `false` past
// the type arrays: a garbage name, a C-stage stray token.
#include <cstdio>
#include <cstring>
template <bool IS_CONSTEXPR, typename T, typename Ptr = const T *>
constexpr auto find (Ptr first, Ptr last, T value, Ptr &out) -> bool {
  for (out = first; out != last; ++out) if (*out == value) return true;
  return false;
}
template <>
inline auto find<false, char> (const char *first, const char *last, char value, const char *&out) -> bool {
  out = static_cast<const char *> (std::memchr (first, value, (size_t) (last - first)));
  return out != nullptr;
}
template <typename Char> int run (const Char *s) {
  const Char *it = s, *end = s + 5;
  if (!find<false, Char> (it, end, '%', it)) return -1;
  return (int) (it - s);
}
template <bool B, typename T> int f (T v) { return B ? 1 : (int) v; }
template <> int f<false, char> (char v) { return 100 + (int) v; }
template <int N, typename T, typename U = T *> int g (T) { return N; }
template <> int g<3, int> (int) { return 33; }
int main () { std::printf ("%d %d %d %d %d\n", run ("ab%cd"), f<false> ('a'), f<true> (2), g<3> (1), g<4> (1)); }
