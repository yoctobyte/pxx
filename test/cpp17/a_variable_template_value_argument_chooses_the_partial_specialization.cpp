#include <cstdio>
#include <cstddef>
// a variable template as a non-type template argument, in a pack
// expansion: the partial specialization matches (variant's
// _Multi_array<..., variant_size_v<remove_reference_t<_Variants>>...>)
template <class T> struct Sz { static constexpr std::size_t value = sizeof(T); };
template <class T> inline constexpr std::size_t sz_v = Sz<T>::value;
template <std::size_t... D> struct M { int a() const { return 0; } };
template <std::size_t F, std::size_t... R> struct M<F, R...> { int a() const { return (int)F; } };
template <class V> struct G1 { using T = M<sz_v<V>>; };
template <class... Vs> struct G2 { using T = M<sz_v<Vs>...>; };
int main() {
  std::printf("%d %d %d\n", typename G1<int>::T().a(), typename G2<long, int>::T().a(), M<sz_v<short>>().a());
}
