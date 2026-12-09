// equal to g++: a partial specialization deduces a value parameter from a
// written argument that is an expression (et<(256)>; gcc tree.h's
// extended_tree<WIDEST_INT_MAX_PRECISION>), so wide-int's operator< and
// binary_traits' defaulted arguments resolve (gcc lto-symtab.cc, tree.h:6760)
#include <stdio.h>
template <typename T> struct tr;
template <int N> struct et { long v; };
template <int N> struct tr <et <N> > { static const int pt = N == 128 ? 2 : 3; };
template <int N> struct tr2 { static const int pt = N == 128 ? 2 : 3; };
template <typename T, int P = tr <T>::pt> struct Q { static const int v = P; };
template <typename T, int P = T::w> struct R { static const int v = P; };
template <int N> struct et2 { static const int w = N + 1; };
typedef et <(256)> E;
static void f1 () {
  printf ("%d %d\n", tr <E>::pt, Q <E>::v);
  printf ("%d\n", R <et2 <(5)> >::v);
  printf ("%d\n", Q <et <256> >::v);
}
namespace wi {
  enum precision_type { FLEXIBLE_PRECISION, VAR_PRECISION, INL_CONST_PRECISION, CONST_PRECISION };
  template <typename T> struct int_traits;
  template <typename T1, typename T2,
            enum precision_type P1 = int_traits <T1>::precision_type,
            enum precision_type P2 = int_traits <T2>::precision_type>
  struct binary_traits;
  template <typename T1, typename T2>
  struct binary_traits <T1, T2, INL_CONST_PRECISION, INL_CONST_PRECISION>
  { typedef bool signed_predicate_result; };
  template <typename T1, typename T2>
  struct binary_traits <T1, T2, CONST_PRECISION, CONST_PRECISION>
  { typedef bool signed_predicate_result; };
  template <int N> struct extended_tree { long v; };
  template <typename T1, typename T2> bool lts_p (const T1 &x, const T2 &y) { return x.v < y.v; }
}
template <typename storage> struct generic_wide_int : public storage { };
namespace wi {
  template <typename storage>
  struct int_traits < generic_wide_int <storage> > : public wi::int_traits <storage> { };
  template <int N>
  struct int_traits <extended_tree <N> >
  {
    static const enum precision_type precision_type
      = N == ((64 + 4 + 64 - 1) & ~(64 - 1)) ? INL_CONST_PRECISION : CONST_PRECISION;
  };
}
template <typename T1, typename T2>
inline typename wi::binary_traits <T1, T2>::signed_predicate_result
operator < (const T1 &x, const T2 &y) { return wi::lts_p (x, y); }
namespace wi { typedef extended_tree <(2048 * 64)> widest_extended_tree; typedef const generic_wide_int <widest_extended_tree> tree_to_widest_ref; tree_to_widest_ref to_widest (long t); }
inline wi::tree_to_widest_ref wi::to_widest (long t) { generic_wide_int <widest_extended_tree> r; r.v = t; return r; }
typedef generic_wide_int <wi::extended_tree <128> > W;
inline bool tree_int_cst_lt (long a, long b) { return wi::to_widest (a) < wi::to_widest (b); }
typedef generic_wide_int <wi::extended_tree <64> > O;
int main () {
  f1 ();
  W a, b; a.v = 3; b.v = 5; O c, d; c.v = 7; d.v = 2;
  printf ("%d %d %d %d\n", a < b, b < a, c < d, (int) tree_int_cst_lt (1, 2));
  return 0;
}
