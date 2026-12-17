// A constexpr function with an assert folds: glibc's assert is
// `(cond && "message") ? static_cast<void> (0) : __assert_fail (...)`, a
// string literal in a logical operand and a cast to void. llvm
// TrailingObjects' `enum { Size = totalSizeToAlloc<Tys...> (Counts...) }`
// reaches alignTo and divideCeil, which assert.
#include <cassert>
#include <cstdint>
#include <cstdio>
template <uint64_t Align> constexpr uint64_t alignTo(uint64_t Value) {
  static_assert(Align != 0u, "Align must be non-zero");
  return (Value + Align - 1) / Align * Align;
}
constexpr uint64_t divideCeil(uint64_t N, uint64_t D) { assert(D && "zero"); return N / D + (N % D != 0); }
constexpr uint64_t alignTo2(uint64_t Value, uint64_t Align) {
  assert(Align != 0u && "Align can't be 0.");
  uint64_t C = divideCeil(Value, Align);
  return C * Align;
}
constexpr int pick(int x) { assert(!"never" || x > 0); return x || "fallback" ? x * 2 : 0; }
template <class T> struct X { enum { Size = alignTo<alignof(T)>(5) + alignTo2(7, 4) }; char b[Size]; };
static_assert(alignTo2(9, 8) == 16, "");
static_assert(pick(3) == 6, "");
int main() { std::printf("%zu %zu %d\n", sizeof(X<double>), sizeof(X<char>), (int)X<int>::Size); }
