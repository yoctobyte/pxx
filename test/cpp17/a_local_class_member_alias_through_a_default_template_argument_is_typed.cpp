// fmt FMT_STRING: a local class member alias over decltype (s[0]), read
// through a function template default argument Char = fsc_t<S>, is the
// character type (Char stayed the decltype and its name was mangled from it).
#include <cstdio>
#include <type_traits>
template <typename T> using rcv = std::remove_cv_t<std::remove_reference_t<T>>;
struct base {};
template <typename S, typename = void> struct fsc {};
template <typename S> struct fsc<S, std::enable_if_t<std::is_base_of<base, S>::value>> { using type = typename S::char_type; };
template <typename S> using fsc_t = typename fsc<S>::type;
template <typename S, typename Char = fsc_t<S>> int ff (const S &) { return std::is_same<Char, wchar_t>::value * 10 + (int) sizeof (Char); }
#define MK(s) [] { struct CS : base { using char_type = rcv<decltype (s[0])>; }; return CS (); }()
int main () { std::printf ("%d %d\n", ff (MK (L"{}")), ff (MK ("{}"))); }
