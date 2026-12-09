// Shapes from gcc's own sources (rtl.h, wide-int.h, stl_uninitialized.h),
// each equal to g++:
// - D* against overloads taking const B* and B*: the less qualified wins
//   ([over.ics.rank]/3.2.6; INSN_UID)
// - a partial specialization written with enumerators, chosen by defaults
//   that read static const members initialized with enumerators
//   (wi::binary_traits)
// - a constexpr local of a function template as a template argument
//   (__uninitialized_default_n's __can_fill)
// - an alias template over a still-dependent pack used as a base (no loop)
#include <stdio.h>

struct rtx_def { int u; };
struct rtx_insn : rtx_def { };
inline int UID(const rtx_def*) { return 1; }
inline int& UID(rtx_def* x) { return x->u; }

enum precision_type { FLEXIBLE_PRECISION, VAR_PRECISION, CONST_PRECISION };
template<typename T> struct int_traits;
template<> struct int_traits<long> { static const enum precision_type precision_type = FLEXIBLE_PRECISION; };
template<> struct int_traits<int> { static const enum precision_type precision_type = CONST_PRECISION; };
template<typename T1, typename T2, enum precision_type P1 = int_traits<T1>::precision_type,
         enum precision_type P2 = int_traits<T2>::precision_type> struct binary_traits;
template<typename T1, typename T2> struct binary_traits<T1, T2, FLEXIBLE_PRECISION, FLEXIBLE_PRECISION> { typedef long result_type; };
template<typename T1, typename T2> struct binary_traits<T1, T2, FLEXIBLE_PRECISION, CONST_PRECISION> { typedef short result_type; };

template<bool B> struct impl { template<class T> static int go(T) { return B ? 1 : 2; } };
template<class T> int fill(T x) { constexpr bool c = sizeof(T) > 2; return impl<c>::go(x); }

template<class T, class...> using first_t = T;
template<class... B> struct holder : first_t<rtx_def, B...> { };

int main() {
  rtx_insn i;
  i.u = 7;
  UID(&i) += 1;
  printf("%d %d\n", UID(&i), UID((const rtx_def*)&i));
  binary_traits<long, long>::result_type a = 1;
  binary_traits<long, int>::result_type b = 2;
  printf("%d %d\n", (int)sizeof(a) + (int)a, (int)sizeof(b) + (int)b);
  printf("%d %d\n", fill(1), fill('a'));
  holder<int, char> h;
  h.u = 5;
  printf("%d\n", h.u);
  return 0;
}
