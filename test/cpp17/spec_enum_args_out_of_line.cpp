// gcc's tree.h:6679 (wide-int): out-of-line members of namespace-qualified
// partial specializations told apart by an enumerator argument, and of an
// explicit specialization beside a partial one. Parse-time specialization
// choice (CpMatchSpec): enumerators compared, template<> preferred.
#include <stdio.h>
template <typename T> struct gw : T { gw() {} gw(int k) { this->v = k; } };
namespace wi {
  enum precision_type { VAR_PRECISION, INL_CONST_PRECISION, CONST_PRECISION };
  template <typename T, precision_type P> struct ints_for { static int zero(const T &x); };
  template <typename T> struct ints_for<T, VAR_PRECISION> { static int zero(const T &x); };
  template <int N> struct extended_tree { int v; };
  struct unextended_tree { int v; };
  template <int N>
  struct ints_for<gw<extended_tree<N> >, INL_CONST_PRECISION> {
    typedef gw<extended_tree<N> > extended;
    static extended zero(const extended &);
  };
  template <int N>
  struct ints_for<gw<extended_tree<N> >, CONST_PRECISION> {
    typedef gw<extended_tree<N> > extended;
    static extended zero(const extended &);
  };
  template <>
  struct ints_for<gw<unextended_tree>, VAR_PRECISION> {
    typedef gw<unextended_tree> unextended;
    static unextended zero(const unextended &);
  };
}
template <int N>
inline gw<wi::extended_tree<N> >
wi::ints_for<gw<wi::extended_tree<N> >, wi::INL_CONST_PRECISION>::zero(const extended &x) { return gw<wi::extended_tree<N> >(x.v + N); }
template <int N>
inline gw<wi::extended_tree<N> >
wi::ints_for<gw<wi::extended_tree<N> >, wi::CONST_PRECISION>::zero(const extended &x) { return gw<wi::extended_tree<N> >(x.v * N); }
inline gw<wi::unextended_tree>
wi::ints_for<gw<wi::unextended_tree>, wi::VAR_PRECISION>::zero(const unextended &x) { return gw<wi::unextended_tree>(x.v - 1); }
int main() {
  gw<wi::extended_tree<3> > g(4);
  gw<wi::unextended_tree> u(9);
  /* calling through the specializations is sema's: not chosen yet there */
  printf("%d %d\n", g.v, u.v);
  return 0;
}
