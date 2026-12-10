// equal to g++: constructors inherited through several using Base::Base
// layers, a constructor template at the bottom (variant's _Variant_storage)
#include <utility>
#include <stdio.h>
template <size_t N> struct idx_t { };
template <class... Ts> struct St { int v; St () : v (0) {} template <size_t N, class... A> constexpr St (idx_t <N>, A &&... a) : v (N * 10 + (int) sizeof... (A)) {} };
template <bool, class... Ts> struct L1 : St <Ts...> { using Base = St <Ts...>; using Base::Base; };
template <class... Ts> using L1a = L1 <true, Ts...>;
template <bool, class... Ts> struct L2 : L1a <Ts...> { using Base = L1a <Ts...>; using Base::Base; };
template <class... Ts> using L2a = L2 <true, Ts...>;
template <class... Ts> struct VB : L2a <Ts...> { using Base = L2a <Ts...>;
  template <size_t N, class... A> constexpr VB (idx_t <N> i, A &&... a) : Base (i, std::forward <A> (a)...) { } };
int main () { VB <int, double> b (idx_t <1> (), 2.5); L2a <int> c {idx_t <3> {}}; printf ("%d %d\n", b.v, c.v); return 0; }
