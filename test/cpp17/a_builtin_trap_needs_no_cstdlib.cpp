#include <cstdio>
// __builtin_trap in a unit that includes no <cstdlib> (llvm
// yaml-parser-fuzzer's LLVM_BUILTIN_TRAP), and one that does below
static int check(int ok) {
  if (!ok) __builtin_trap();
  return 7;
}
int main() { std::printf("%d\n", check(1)); }
