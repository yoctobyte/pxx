// A generic lambda's init-captures, used in its body: `[x = k] (auto a) {
// return a + x; }` was "`x` was not declared", the instance's parameters
// were placed straight under the closure, past the block scope that holds
// the init-captures (llvm VPlanTransforms.cpp, `[WideMember0, Idx = I]
// (const auto &P)` inside a structured-binding loop).
#include <cstdio>
#include <memory>
#include <utility>
#include <vector>
template <class F> bool any(const std::vector<std::pair<int, int>> &v, F f) {
  for (auto &p : v) if (f(p)) return true;
  return false;
}
int main() {
  int k = 4;
  auto f = [x = k, &r = k](auto a) { r += 1; return a + x; };
  int i1 = f(3);
  double d1 = f(0.5);
  std::printf("%d %.1f %d\n", i1, d1, k);
  auto p = std::make_unique<int>(9);
  auto g = [q = std::move(p), s = 2](auto m) { return [t = *q * s, m](auto z) { return t + m + z; }; };
  std::printf("%d %d\n", g(1)(10), p ? 1 : 0);
  std::vector<std::pair<int, int>> v{{0, 5}, {1, 7}, {2, 9}};
  int hits = 0;
  for (const auto &[I, V] : v)
    if (any(v, [V, Idx = I](const auto &P) { const auto &[OpIdx, OpV] = P; return OpIdx == Idx && OpV == V; }))
      ++hits;
  std::printf("%d\n", hits);
}
