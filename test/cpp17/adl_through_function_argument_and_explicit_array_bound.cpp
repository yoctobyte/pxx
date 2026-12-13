// Two lookup/deduction gaps fmt met:
// 1. ADL through an argument that is a function: the namespaces of its
//    parameter and return types are searched ([basic.lookup.argdep]/2;
//    fmt's do_report_error (format_system_error, ...) from namespace fmt).
// 2. An explicit first template argument leaves N to deduce from
//    `const C (&)[N]` (fmt's compile_string_to_view<char_type> (s)).
#include <cstdio>
namespace lib {
  namespace detail {
    struct buf { int n = 0; };
    void fmt_sys (buf &b, int c, const char *) { b.n = c; }
    using ff = void (*) (buf &, int, const char *);
    int report (ff f, int c, const char *m) { buf b; f (b, c, m); return b.n; }
    struct tag {};
    int ret_only (int) { return 1; }
    tag mk () { return tag (); }
    int via_ret (tag (*) ()) { return 9; }
  }
  int top (int c) { return report (detail::fmt_sys, c, "x"); }
  int top2 () { return via_ret (detail::mk); }
  int top3 () { return via_ret (&detail::mk); }
}
template <typename C, unsigned long N> constexpr unsigned long len (const C (&)[N]) { return N; }
template <typename C> struct sv { const C *p; constexpr sv (const C *q) : p (q) {} };
template <typename C> constexpr unsigned long len (sv<C>) { return 0; }
template <typename C, unsigned long N> constexpr unsigned long len2 (const C (&)[N]) { return N; }
int main () {
  const char a[4] = "abc";
  auto l = [] {
    struct S { unsigned long v () const { return len<char> ("hello"); } };
    return S ().v ();
  };
  printf ("%d %d %d\n", lib::top (7), lib::top2 (), lib::top3 ());
  printf ("%d %d %d %d %d %d\n", (int) len<char> ("hello"), (int) len ("hello"), (int) len2<char> ("hello"),
          (int) len<char> (a), (int) len2<char, 3> ("ab"), (int) l ());
}
