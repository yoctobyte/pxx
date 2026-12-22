// S = decltype (s), s a lambda's result holding a local class: fsc<S>
// matches the partial specialization over is_base_of<base, S> (fmt
// FMT_STRING through format_string_char<S>).
#include <cstdio>
#include <type_traits>
template <typename T> using rcv = std::remove_cv_t<std::remove_reference_t<T>>;
struct base {};
template <typename S, typename = void> struct fsc {};
template <typename S> struct fsc<S, std::enable_if_t<std::is_base_of<base, S>::value>> { using type = typename S::char_type; };
int main () {
  auto s = [] {
    struct CS : base { using char_type = rcv<decltype (L"{}"[0])>; };
    return CS ();
  }();
  using S = decltype (s);
  std::printf ("%d %d\n", (int) std::is_same<S::char_type, wchar_t>::value, (int) std::is_same<fsc<S>::type, wchar_t>::value);
}
