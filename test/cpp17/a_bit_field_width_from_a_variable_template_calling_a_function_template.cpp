#include <cstdio>
#include <cstdint>
#include <type_traits>
// a bit-field after another whose width is a variable template whose
// initializer calls a function template still to deduce (llvm
// BitmaskEnum.h's BitWidth<E>, clang Type.h's `unsigned Dependence :
// llvm::BitWidth<TypeDependence>;`): the layout asks before sema reached it
namespace l {
template <typename E> constexpr std::underlying_type_t<E> to_underlying(E e) {
  return static_cast<std::underlying_type_t<E>>(e);
}
template <typename E, typename = void> struct is_bm : std::false_type {};
template <typename E>
struct is_bm<E, std::enable_if_t<sizeof(E::LARGEST) >= 0>> : std::true_type {};
constexpr unsigned bitWidth(uint64_t v) { return v ? 1 + bitWidth(v >> 1) : 0; }
template <typename E, typename = std::enable_if_t<is_bm<E>::value>>
constexpr unsigned BitWidth = bitWidth(uint64_t{l::to_underlying(E::LARGEST)});
}
struct S { enum TD : unsigned char { A = 1, B = 2, C = 16, LARGEST = C }; };
using TD = S::TD;
struct Bits {
  unsigned Kind : 8;
  unsigned Dependence : l::BitWidth<TD>;
  unsigned Rest : 4;
};
int main() {
  Bits b{};
  b.Dependence = 21; b.Rest = 9; b.Kind = 200;
  std::printf("%u %u %u %u %zu\n", l::BitWidth<TD>, b.Dependence, b.Rest, b.Kind, sizeof(Bits));
}
