// `template <auto A>` given explicitly takes the argument's type
// ([temp.param]/4): decltype (A), the mangled name (Lh128E) and arithmetic
// in that type. It was int for every argument, so llvm MathExtras'
// alignTo<static_cast<uint8_t> (128)> (uint8_t (200)) computed 256, not 0.
// (uint8_t) 1 and 1 are two instances.
#include <cstdio>
#include <cstdint>
#include <type_traits>
template <auto A> constexpr int sz() { return sizeof(decltype(A)); }
template <auto A> constexpr bool isu8() { return std::is_same<decltype(A), uint8_t>::value; }
template <typename U, typename V> using common_uint = std::common_type_t<std::make_unsigned_t<U>, std::make_unsigned_t<V>>;
template <typename N, typename D> constexpr auto divideCeil(N n, D d) { return n / d + (n % d != 0); }
template <auto Align, typename V, typename T = common_uint<decltype(Align), V>>
constexpr T alignTo(V Value) { T CeilDiv = divideCeil(Value, Align); return CeilDiv * Align; }
int main() {
  std::printf("%d %d %d %d\n", sz<static_cast<uint8_t>(128)>(), sz<(short)3>(), sz<5L>(), sz<'c'>());
  std::printf("%d %d %d\n", isu8<1>(), isu8<(uint8_t)1>(), isu8<static_cast<uint8_t>(128)>());
  std::printf("%u %u %llu\n", (unsigned)alignTo<static_cast<uint8_t>(128)>(static_cast<uint8_t>(200)),
              (unsigned)alignTo<static_cast<uint8_t>(16)>(static_cast<uint8_t>(17)), (unsigned long long)alignTo<8u>(13ull));
  std::printf("%zu\n", sizeof(alignTo<static_cast<uint8_t>(4)>(static_cast<uint8_t>(5))));
}
