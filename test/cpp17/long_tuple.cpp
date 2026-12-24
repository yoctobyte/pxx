// A std::tuple of n elements is a chain of n base classes. Walks over the bases
// stopped at 32 or 64: element 65 did not compile, and what a class past level
// 32 needs (a destructor, a copy) was answered "nothing".
#include <cstdio>
#include <tuple>
#include <utility>
static int live;
struct Q { int v; Q(int v) : v(v) { live++; } Q(const Q &o) : v(o.v) { live++; } ~Q() { live--; } };
struct P { const char *n; int v; P(const char *n, int v) : n(n), v(v) {} };
template <std::size_t> using IntT = int;
template <std::size_t... I> std::tuple<IntT<I>..., Q> make(std::index_sequence<I...>) { return std::tuple<IntT<I>..., Q>(int(I)..., Q(7)); }
template <std::size_t> using PT = P;
template <std::size_t... I> std::tuple<PT<I>...> ps(std::index_sequence<I...>) { return std::tuple<PT<I>...>(P("p", int(I))...); }
template <int N> struct D : D<N - 1> { };
template <> struct D<0> { Q q; D() : q(5) {} };
int main() {
  { auto q = make(std::make_index_sequence<50>()); auto r = q; printf("%d %d %d\n", live, std::get<50>(r).v, std::get<49>(r)); }
  printf("%d\n", live);
  { D<70> d; D<70> e(d); D<0> &b = e; printf("%d %d\n", live, b.q.v); }
  printf("%d\n", live);
  auto p = ps(std::make_index_sequence<72>());
  printf("%s %d %d\n", std::get<71>(p).n, std::get<71>(p).v, std::get<0>(p).v);
}
