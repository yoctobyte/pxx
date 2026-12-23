// `struct PN { static constexpr unsigned K = 3; typedef std::array<T, K> AA; }`:
// the typedef's template-id keeps K as an expression. Under an instantiation
// context the class's static member counted as dependent, so PN::AA never
// keyed as its instance std::array<T, 3>: __is_same in a base's argument was
// false, and std::optional<PN::AA>'s _Tp was not the array its constructors
// deduce, so every converting constructor stayed viable, "ambiguous for a
// call to optional" (llvm MicrosoftDemangle, PointerAuthQualifierNode::ArgArray)
#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <type_traits>
template <class T, std::size_t N> struct Arr { T v[N]; };
struct PN {
  static constexpr unsigned K = 3;
  enum { E = 2 };
  typedef std::array<uint64_t, K> AA;
  typedef Arr<int, K> BB;
  typedef Arr<int, E> CC;
};
template <class T, T v> struct IC { static constexpr T value = v; };
template <class A, class B> struct IS : IC<bool, __is_same (A, B)> {};
std::optional<PN::AA> f (bool b) { PN::AA a; for (unsigned i = 0; i < PN::K; i++) a[i] = i + 1; if (b) return std::nullopt; return a; }
int main () {
  auto x = f (false);
  std::printf ("%d %d %d\n", (int) (*x)[2], (int) f (true).has_value (), (int) x.has_value ());
  std::printf ("%d %d %d %d\n", (int) IS<PN::BB, Arr<int, 3>>::value, (int) std::is_same<PN::AA, std::array<uint64_t, 3>>::value,
               (int) std::is_same<std::remove_cv_t<std::remove_reference_t<const PN::AA &>>, std::array<uint64_t, 3>>::value,
               (int) IS<PN::CC, Arr<int, 2>>::value);
}
