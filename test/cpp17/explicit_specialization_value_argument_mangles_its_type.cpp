// an explicit specialization of a function template over a value
// parameter, reached from the primary's recursion: its written argument
// `1` carried no type, and the symbol was _ZN4llvm6CTLog2IL?1EEEmv, a
// stray token to the C back end (llvm MathExtras.h's CTLog2, through
// YAMLTraits.cpp)
#include <cstddef>
#include <cstdio>
template <size_t kValue> constexpr size_t CTLog2() { return 1 + CTLog2<kValue / 2>(); }
template <> constexpr size_t CTLog2<1>() { return 0; }
template <int N> int down() { return N + down<N - 1>(); }
template <> int down<0>() { return 100; }
int main() {
  size_t n = 8;
  std::printf("%zu %zu %d\n", CTLog2<8>(), CTLog2<2>() + n, down<3>());
  return 0;
}
