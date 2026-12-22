// A parameter whose template arguments go through an alias of a dependent
// member type (conditional_t) is a non-deduced context: the defaulted
// template parameter takes its default and the argument converts. fmt's
// vformat_to (OutputIt, const S &, basic_format_args<buffered_context<Char>>)
// had no viable function for a format_arg_store argument (xchar-test).
#include <cstdio>
#include <type_traits>
template <typename C> struct args { int v; template <int N> args (const int (&a)[N]) : v (N) {} };
template <typename Ch> using ctx = std::conditional_t<std::is_same<Ch, char>::value, int, long>;
template <typename S> using chr = std::remove_cv_t<std::remove_extent_t<S>>;
template <typename S, typename Ch = chr<S>> int vf (const S &s, args<ctx<Ch>> a) { return a.v * 10 + (int) sizeof (Ch); }
int main () { int st[3] = {1, 2, 3}; std::printf ("%d %d\n", vf (L"ab", st), vf ("ab", st)); }
