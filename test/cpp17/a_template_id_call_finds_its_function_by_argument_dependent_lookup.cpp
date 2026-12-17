// A template-id call, get<N> (x), is looked up by ADL as any unqualified
// call: fmt's `using std::get; ... get<Is> (declval<Tuple> ())` over a
// global tuple-like type found only std::get (ranges-test's tuple_like).
#include <cstdio>
#include <tuple>
#include <utility>
#include <type_traits>
struct tl {
  int i; double d;
  template <std::size_t N> auto get () const noexcept -> std::enable_if_t<N == 0, int> { return i; }
  template <std::size_t N> auto get () const noexcept -> std::enable_if_t<N == 1, double> { return d; }
};
template <std::size_t N> auto get (const tl &t) noexcept -> decltype (t.get<N> ()) { return t.get<N> (); }
namespace std {
template <> struct tuple_size<tl> : std::integral_constant<size_t, 2> {};
template <size_t N> struct tuple_element<N, tl> { using type = decltype (std::declval<tl> ().get<N> ()); };
}
namespace lib {
namespace tup {
using std::get;
template <typename Tp, std::size_t... Is> auto getf (std::index_sequence<Is...>) -> std::tuple<decltype (get<Is> (std::declval<Tp> ()))...>;
}
}
int main () {
  using C = decltype (lib::tup::getf<tl> (std::index_sequence<0, 1> ()));
  std::printf ("%d %d\n", (int) std::is_same<C, std::tuple<int, double>>::value, (int) get<1> (tl {1, 2.5}));
}
