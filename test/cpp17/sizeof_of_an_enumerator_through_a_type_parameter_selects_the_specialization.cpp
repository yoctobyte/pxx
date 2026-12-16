// sizeof (E::name) in a partial specialization's argument, E bound to an
// enumeration: well-formed when E has that enumerator, a substitution
// failure when it has not. pxx looked the name up only as a class member,
// so no enum matched and is_bm<F> took the primary; largest<F> had no
// value. llvm's BitmaskEnum.h tests `sizeof (E::LLVM_BITMASK_LARGEST_
// ENUMERATOR) >= 0` (reported by frank, from LLVM unit tests).
#include <cstdio>
#include <type_traits>
namespace bm {
template <typename E, typename Enable = void> struct is_bm : std::false_type {};
template <typename E> struct is_bm<E, std::enable_if_t<sizeof (E::LARGEST) >= 0>> : std::true_type {};
template <typename E, typename Enable = void> struct largest;
template <typename E> struct largest<E, std::enable_if_t<sizeof (E::LARGEST) >= 0>> {
  using U = std::underlying_type_t<E>;
  static constexpr U value = static_cast<U> (E::LARGEST);
};
enum class F { A = 1, B = 2, LARGEST = B };
enum class G { A };
enum H { HA = 4, LARGEST = HA };
}
namespace bm {
int run () { std::printf ("%d %d %d %d\n", (int) bm::is_bm<bm::F>::value, (int) bm::is_bm<bm::G>::value, (int) bm::largest<bm::F>::value, (int) bm::is_bm<bm::H>::value); return 0; }
}
int main () { return bm::run (); }
