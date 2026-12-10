// equal to g++: a template-id written without its defaulted arguments
// (X<char> of `template <typename A, typename B = int> class X`) matches a
// partial specialization written against all of them; gcc's poly-int.h
// poly_coeff_traits picks its VAR_PRECISION form for wide_int_ref =
// generic_wide_int<wide_int_ref_storage<false>> through
// int_traits<wide_int_ref_storage<SE, HDP>>
#include <stdio.h>
template <typename A, typename B = int> class X { public: long v; };
template <int A, int B = 3> class Z { public: long v; };
template <bool SE, bool HDP = true> class W;
typedef W <false> wref;
template <typename T> struct tr { static const int k = 0; };
template <typename A, typename B> struct tr <X <A, B> > { static const int k = sizeof (B); };
template <int A, int B> struct tr <Z <A, B> > { static const int k = A * 10 + B; };
template <bool SE, bool HDP> struct tr <W <SE, HDP> > { static const int k = HDP ? 50 + SE : 5; };
template <bool SE, bool HDP> class W { public: long v; };
int main ()
{
  printf ("%d %d %d %d %d\n", tr <X <char> >::k, tr <X <char, short> >::k,
          tr <Z <1> >::k, tr <wref>::k, tr <W <true, false> >::k);
  return 0;
}
