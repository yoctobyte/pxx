// A name a block scope's using-directive brings in is found as if declared
// in the nearest namespace enclosing both ([namespace.udir]/2), so a member
// of the enclosing class hides it. In fmt's fstring constructor, `using
// namespace detail;` made arg_pack () the class template detail::arg_pack
// (deduced as arg_pack<>) instead of the member alias arg_pack<T...>: "no
// viable function for a call to format_string_checker" (fmt's args-test).
#include <cstdio>
#include <cstddef>
namespace detail {
template <typename T> constexpr T max_of (T a, T b) { return a > b ? a : b; }
template <typename... T> struct arg_pack {};
template <typename T> struct tc { static constexpr int value = sizeof (T); };
template <typename Char, int N> class checker {
  int types_[max_of<size_t> (1, N)];
 public:
  template <typename... T>
  constexpr explicit checker (const Char *s, arg_pack<T...>) : types_ {tc<T>::value...} { (void) s; }
  constexpr int first () const { return types_[0]; }
};
template <typename C, typename H> constexpr void parse (const C *, H &&h) { (void) h; }
}
template <typename... T> struct fstring {
  using ck = detail::checker<char, int (sizeof... (T))>;
  using arg_pack = detail::arg_pack<T...>;
  const char *str;
  int v;
  template <size_t N> fstring (const char (&s)[N]) : str (s) {
    using namespace detail;
    parse<char> (str, ck (str, arg_pack ()));
    v = ck (s, arg_pack ()).first ();
  }
};
namespace q { int k = 7; }
int k = 1;
struct S { static constexpr int k = 3; static int f () { using namespace q; return k; } };
int g () { using namespace q; return ::k + q::k; }
int main () { fstring<double, int> a ("x"); fstring<> b ("y"); std::printf ("%d %d %d %d\n", a.v, b.v, S::f (), g ()); }
