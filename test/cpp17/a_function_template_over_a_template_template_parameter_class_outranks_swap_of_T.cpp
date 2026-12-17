// Partial ordering of swap (T &, T &) against swap (bj<O, A, S, B> &,
// bj<O, A, S, B> &) with O and A template template parameters: the second is
// more specialized. Each of its parameter types was synthesized apart, two
// unique types, so T could not be deduced from both, neither was more
// specialized, and std::swap (j1, j2) was ambiguous (nlohmann's std::swap
// overload for basic_json, the unit-custom-base-class test).
#include <cstdio>
#include <utility>
#include <map>
#include <vector>
namespace nl {
template <template <class, class, class...> class O = std::map, template <class, class...> class A = std::vector, class S = int, class B = void>
struct bj { int v; void swap (bj &o) { int t = v; v = o.v + 100; o.v = t + 100; } };
}
namespace std {
template <template <class, class, class...> class O, template <class, class...> class A, class S, class B>
inline void swap (nl::bj<O, A, S, B> &a, nl::bj<O, A, S, B> &b) noexcept (is_nothrow_move_constructible<nl::bj<O, A, S, B>>::value) { a.swap (b); }
}
template <class, class> struct M2 {};
template <template <class, class> class O = M2, class S = int> struct bk { int v; };
namespace q {
template <class T> int sw (T &, T &) { return 1; }
template <template <class, class> class O, class S> int sw (bk<O, S> &, bk<O, S> &) { return 2; }
template <class T> int sw (T &, const T &) { return 3; }
}
int main () {
  nl::bj<> x {1}, y {2}; std::swap (x, y);
  int i = 1, j = 2; std::swap (i, j);
  bk<> p {1}, r {2}; const bk<> c {3};
  std::printf ("%d %d %d %d %d %d\n", x.v, y.v, i, q::sw (p, r), q::sw (i, j), q::sw (p, c));
}
