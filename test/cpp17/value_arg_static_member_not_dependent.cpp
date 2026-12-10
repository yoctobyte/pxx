// equal to g++: a value template argument written as a qualified static member
// (wirs<Y::s, false>, gcc's WIDE_INT_REF_FOR (rtx_mode_t) in plain code) is
// not dependent: partial specializations match it
#include <stdio.h>
namespace wi { template <typename T> struct int_traits; }
template <bool SE, bool HDP = true> struct wirs { static const int k = SE * 10 + HDP; };
struct X { };
namespace wi { template <> struct int_traits <X> { static const bool is_sign_extended = true; }; }
struct Y { static const bool s = true; };
template <typename T> struct tr { static const int v = 0; };
template <bool SE, bool HDP> struct tr <wirs <SE, HDP> > { static const int v = 100 + wirs <SE, HDP>::k; };
int main () {
  printf ("%d %d %d %d\n", wirs <wi::int_traits <X>::is_sign_extended, false>::k,
          tr <wirs <wi::int_traits <X>::is_sign_extended, false> >::v, tr <wirs <Y::s, false> >::v, tr <wirs <true, false> >::v);
  return 0;
}
