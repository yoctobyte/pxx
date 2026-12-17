// A constexpr call whose argument is a pack expansion of a non-type
// parameter pack folds, one argument per element, also in a class
// template instance's enumerator evaluated from the pattern: llvm
// TrailingObjects' FixedSizeStorage<...>::with_counts<N...>::Size =
// totalSizeToAlloc<Tys...> (Counts...).
#include <cstdio>
#include <cstddef>
template <class A, class B> struct Second { typedef B type; };
struct Base0 { static constexpr size_t impl(size_t s) { return s; } };
template <class... Ts> struct Lvl : Base0 {
  static constexpr size_t impl(size_t s, size_t c, typename Second<Ts, size_t>::type... more) {
    return Base0::impl(s + c * 2);
  }
};
template <class... Ts> struct TO {
  template <class... Us> static constexpr size_t total(typename Second<Ts, size_t>::type... Counts) { return 8 + Lvl<>::impl(0, Counts...); }
  template <class... Us> struct FS { template <size_t... Counts> struct with { enum { Size = total<Us...>(Counts...) }; struct type { char buf[Size]; }; }; };
};
constexpr size_t plain(size_t a) { return a + 1; }
template <size_t... C> struct W { enum { S = plain(C...) }; };
using FSS = TO<short>::FS<short>;
using WT = FSS::with<3>;
int main() {
  std::printf("%d %zu %zu\n", (int)W<4>::S, TO<short>::total<short>(3), (size_t)WT::Size);
}
