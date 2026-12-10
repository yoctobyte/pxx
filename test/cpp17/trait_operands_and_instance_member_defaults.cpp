// Trait operands written as template-ids are their classes
// (is_constructible<pi<WR>, pi<W> &> was 0, so std::pair<int, pi<WR>>
// from a pi<W> had no constructor: gcc emit-rtl, tree-ssa-loop-im); a class
// source converts to a template-id target through its existing instance;
// and a default argument naming the class template's parameter
// (num_elements = N, gcc trailing_wide_ints) takes the instance's value.
#include <stdio.h>
#include <utility>
#include <type_traits>
struct W { int v; }; struct WR { int v; WR () = default; WR (const W &w) : v (w.v + 1) { } };
template <unsigned N, typename C> struct pi { C c[N]; pi () = default; pi (const pi &) = default; template <typename Ca> pi (const pi<N, Ca> &o) { for (unsigned i = 0; i < N; i++) c[i] = o.c[i]; } };
template <int N> struct tw { static int es (unsigned p, unsigned ne = N) { return (int) (p * 10 + ne); } int me (unsigned p, unsigned ne = N); };
template <int N> int tw<N>::me (unsigned p, unsigned ne) { return (int) (p * 100 + ne); }
int main () {
  pi<1, W> nw; nw.c[0].v = 4;
  printf ("%d %d\n", (int) std::is_constructible<pi<1, WR>, pi<1, W> &>::value, (int) std::is_constructible<pi<1, WR>, int>::value);
  std::pair<int, pi<1, WR>> tv (7, nw);
  std::pair<std::pair<int, int>, int> pp (std::make_pair (1, 2), 3);
  tw<3> t;
  printf ("%d %d %d %d %d %d\n", tv.first, tv.second.c[0].v, pp.first.second, tw<2>::es (5), tw<2>::es (5, 7), t.me (4));
}
