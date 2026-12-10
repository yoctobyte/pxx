// equal to g++: a member typedef naming a non-dependent template-id (gcc's
// binary_traits<...>::result_type = wide_int) is that instance, one type with
// the argument: wi::divmod_trunc (.., WI_BINARY_RESULT (T1, T2) *) deduces
#include <stdio.h>
enum signop { SIGNED, UNSIGNED };
template <typename S> struct gwi : S { };
struct wis { long v; };
typedef gwi <wis> wide_int;
namespace wi {
  enum precision_type { FLEXIBLE_PRECISION, VAR_PRECISION, INL_CONST_PRECISION, CONST_PRECISION };
  template <typename T> struct int_traits;
  template <typename S> struct int_traits <gwi <S> > : public int_traits <S> { };
  template <> struct int_traits <wis> { static const enum precision_type precision_type = VAR_PRECISION; };
  template <typename T1, typename T2,
            enum precision_type P1 = int_traits <T1>::precision_type,
            enum precision_type P2 = int_traits <T2>::precision_type>
  struct binary_traits;
  template <typename T1, typename T2>
  struct binary_traits <T1, T2, VAR_PRECISION, VAR_PRECISION> { typedef wide_int result_type; };
#define WI_BINARY_RESULT(T1, T2) typename wi::binary_traits <T1, T2>::result_type
#define BINARY_FUNCTION template <typename T1, typename T2> WI_BINARY_RESULT (T1, T2)
  BINARY_FUNCTION divmod_trunc (const T1 &, const T2 &, signop, WI_BINARY_RESULT (T1, T2) *);
  wide_int mask (unsigned int, bool, unsigned int);
  template <typename T> T mask (unsigned int, bool);
}
template <typename T1, typename T2>
inline WI_BINARY_RESULT (T1, T2)
wi::divmod_trunc (const T1 &x, const T2 &y, signop sgn, WI_BINARY_RESULT (T1, T2) *rem)
{ wide_int q; q.v = x.v / y.v; rem->v = x.v % y.v; return q; }
wide_int wi::mask (unsigned int p, bool, unsigned int) { wide_int r; r.v = (1L << p) - 1; return r; }
int main () { wide_int w, d, e; w.v = 10; unsigned prec = 8;
  d = wi::divmod_trunc (wi::mask (prec, false, prec), w, UNSIGNED, &e);
  printf ("%ld %ld\n", d.v, e.v); return 0; }
