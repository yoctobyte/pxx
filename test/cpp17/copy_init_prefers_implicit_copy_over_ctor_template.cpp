// Copy-initialization from the class's own type uses the implicit copy (or
// move) constructor when the class declares none, not a constructor
// template that ties with it. pxx resolved among the user constructors
// only: std::swap's _Tp __tmp = std::move (__a) on gcc's
// generic_wide_int took template <T> generic_wide_int (const T &), which
// read the uninitialized len of a default-constructed wide_int, and
// pxx-built cc1 crashed in ifcombine at -O2.
#include <cstdio>
#include <utility>
struct st { int prec, len; st () : prec (0) {} st (const st &x) : prec (x.prec), len (x.len) { std::printf ("st-copy "); }
  template <typename T> st (const T &x) : prec (x.prec), len (x.len) { std::printf ("st-tmpl "); }
  st &operator= (const st &x) { prec = x.prec; len = x.len; std::printf ("st-assign "); return *this; } ~st () {} };
template <typename S> struct gw : public S { gw () {} template <typename T> gw (const T &x) : S (x) { std::printf ("gw-tmpl "); } };
template <typename T> void tswap (T &x, T &y) { T t = std::move (x); x = std::move (y); y = std::move (t); }
int main () { gw<st> a, b; a.len = 1; b.len = 2; gw<st> e = std::move (a); std::printf ("| "); gw<st> f = a; std::printf ("| "); tswap (a, b); std::printf ("| %d %d\n", a.len, b.len); return 0; }
