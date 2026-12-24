// libstdc++'s bitset<N>::set (), reset () and flip () ask
// __builtin_is_constant_evaluated () unguarded. Code that runs is never
// constant evaluation (0); the constant evaluator answers 1. The C stage
// knew no such function: "call to undeclared function" in 11 llvm Analysis
// units through std::bitset.
#include <bitset>
#include <cstdio>
constexpr int when() { return __builtin_is_constant_evaluated() ? 1 : 2; }
static_assert(when() == 1, "a constant evaluation");
int main() {
  std::bitset<130> b;
  b.set();
  std::size_t n1 = b.count();
  b.flip();
  std::size_t n2 = b.count();
  b.set(5).set(129);
  volatile int r = when();
  std::printf("%zu %zu %zu %d\n", n1, n2, b.count(), r);
}
