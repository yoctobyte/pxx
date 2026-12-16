// In a static member or a friend defined in the class there is no this,
// yet a non-static member named in an unqualified call still competes,
// with a contrived object of its class ([over.call.func]/3). The first
// argument became its object, and nlohmann's friend operator>'s
// `compares_unordered (lhs, rhs)` was ambiguous between the static
// (lhs, rhs, inverse = false) and the member (rhs, inverse) const.
#include <cstdio>
struct V {
  int v;
  template <class T> operator T () const { return T (v); }
  static bool cu (const V &l, const V &r, bool inv = false) { return (l.v < r.v) != inv; }
  bool cu (const V &r, bool inv = false) const { return cu (*this, r, inv); }
  friend bool operator> (const V &l, const V &r) { if (cu (l, r)) return false; return r.v < l.v; }
  static int s (const V &a, const V &b) { return cu (a, b) ? 1 : 2; }
};
int main () { V a{1}, b{2}; std::printf ("%d %d %d\n", (int) (a > b), (int) (b > a), V::s (a, b)); }
