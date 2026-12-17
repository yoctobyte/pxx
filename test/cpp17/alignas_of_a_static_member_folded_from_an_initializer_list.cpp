// alignas in a class template whose operand folds only after sema: a
// static constexpr member initialized by std::max over a braced list (llvm
// AlignedCharArrayUnion), or that call written in the alignas itself. The
// clone could not fold it, and the instance asked no alignment at all.
#include <cstdio>
#include <cstddef>
#include <algorithm>
template <typename T, typename... Ts> struct Union {
  static constexpr std::size_t Align = std::max({alignof(T), alignof(Ts)...});
  alignas(Align) char buffer[std::max({sizeof(T), sizeof(Ts)...})];
};
template <typename T, typename... Ts> struct Direct { alignas(std::max({alignof(T), alignof(Ts)...})) char b[1]; };
template <typename T, typename U> struct Two { static constexpr std::size_t Align = std::max(alignof(T), alignof(U)); alignas(Align) char b[1]; };
template <typename T> struct One { static constexpr std::size_t Align = alignof(T); alignas(Align) char b[1]; };
struct alignas(8) A8 { char c; };
struct Holder { char c; Union<char, double> u; };
int main() {
  std::printf("%zu %zu %zu\n", alignof(Union<short, int>), alignof(Union<char, double>), sizeof(Union<char, double, short>));
  std::printf("%zu %zu %zu\n", alignof(Union<char, A8>), alignof(Direct<char, double>), alignof(Two<char, double>));
  std::printf("%zu %zu %zu\n", alignof(One<int>), offsetof(Holder, u), sizeof(Holder));
  Union<char, double> x; std::printf("%d\n", (int)(reinterpret_cast<std::size_t>(&x.buffer) % 8));
}
