// googletest 1.15's ElemFromList (FlatTuple::Get<I>'s return type) picks
// the Nth type with `Apply (Ignore<0 * I>..., R (*) (), ...)`, Ignore's
// constructor being `Ignore (...)`. A constructor with only an ellipsis
// was no converting constructor, so the Nth type for N > 0 stayed
// dependent and Values (kA, kB) of a TestWithParam<std::tuple<E>> failed.
#include <tuple>
#include <utility>
#include <type_traits>
#include <stdio.h>
enum CT { kA = 1, kB = 2 };
template <size_t> struct Ignore { Ignore(...); };
template <class> struct EFLI;
template <size_t... I> struct EFLI<std::index_sequence<I...>> {
  template <class R> static R Apply(Ignore<0 * I>..., R (*)(), ...);
};
template <size_t N, class... T> struct EFL {
  using type = decltype(EFLI<std::make_index_sequence<N>>::Apply(static_cast<T (*)()>(nullptr)...));
};
struct Ig { Ig(...) {} };
template <int> struct IgT { IgT(...) {} };
struct Both { int k; Both(...) : k(1) {} Both(int) : k(2) {} };
static int f(Ig, int k) { return k; }
static int g(IgT<0>, int k) { return k + 1; }
static int b(Both x) { return x.k; }
template <class R> static R h(IgT<0>, R (*)(), ...) { return R(); }
static int one() { return 1; }
int main() {
  int (*p)() = one;
  printf("%d %d\n", b(5), b(p));
  printf("%d %d %d\n", (int) std::is_same<EFL<0, CT, int>::type, CT>::value, (int) std::is_same<EFL<1, CT, int>::type, int>::value, (int) sizeof(EFL<1, char, double>::type));
  EFL<0, CT, CT>::type x = kB;
  std::tuple<CT> t = static_cast<std::tuple<CT>>(x);
  printf("%d\n", (int) std::get<0>(t));
  printf("%d %d %d\n", f(p, 3), g(p, 4), h(p, p));
}
