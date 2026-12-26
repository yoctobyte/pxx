#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <type_traits>
// llvm's PointerUnion over a class not complete yet: its low bits come
// from ConstantLog2<alignof (T)>, which only a member function needs; the
// static_assert of the info class must not make ConstantLog2<0>, whose
// base names itself
template <size_t N> struct ConstantLog2 : std::integral_constant<size_t, ConstantLog2<N / 2>::value + 1> {};
template <> struct ConstantLog2<1> : std::integral_constant<size_t, 0> {};
template <class T> struct Traits;
template <class T> struct Traits<T *> { static constexpr int NumLowBitsAvailable = ConstantLog2<alignof(T)>::value; };
template <class... P> constexpr int lowBits() { return std::min<int>({Traits<P>::NumLowBitsAvailable...}); }
template <class... P> struct UIntTraits { static constexpr int NumLowBitsAvailable = lowBits<P...>(); };
template <class Tr> struct Info {
  static_assert(Tr::NumLowBitsAvailable < 64, "too many bits");
  static constexpr int bits = Tr::NumLowBitsAvailable;
};
template <class... P> struct Union {
  intptr_t v = 0;
  int bits() const { return Info<UIntTraits<P...>>::bits; }
};
struct Outer {
  struct Agg;
  struct Val { Union<long *, Agg *> u; };
  struct Agg { long a; Val v; };
};
int main() { Outer::Val v; std::printf("%d %zu\n", v.u.bits(), sizeof(Outer::Agg)); }
