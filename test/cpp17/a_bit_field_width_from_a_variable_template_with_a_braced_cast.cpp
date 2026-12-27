#include <cstdio>
#include <cstdint>
#include <type_traits>
// a bit-field whose width is a variable template (clang Type.h:
// unsigned Dependence : llvm::BitWidth<TypeDependence>;)
namespace l {
template <class E> struct is_bm : std::false_type {};
constexpr unsigned bitWidth(uint64_t v) { return v ? 1 + bitWidth(v >> 1) : 0; }
template <typename E, typename = std::enable_if_t<is_bm<E>::value>>
constexpr unsigned BitWidth = bitWidth(uint64_t{static_cast<std::underlying_type_t<E>>(E::LARGEST)});
}
enum class TD : uint8_t { None = 0, A = 1, B = 2, C = 4, LARGEST = C };
template <> struct l::is_bm<TD> : std::true_type {};
struct Bits {
  unsigned Kind : 8;
  unsigned Dependence : l::BitWidth<TD>;
  unsigned Rest : 4;
};
int main() {
  Bits b{};
  b.Dependence = 5; b.Rest = 9; b.Kind = 200;
  std::printf("%u %u %u %u\n", l::BitWidth<TD>, b.Dependence, b.Rest, b.Kind);
}
