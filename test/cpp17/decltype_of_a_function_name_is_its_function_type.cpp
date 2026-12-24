// decltype (f) of a function f is its function type ([dcl.type.decltype]/1.3),
// not a reference to it.
// std::priority_queue<P, std::vector<P>, decltype (cmp) *> q (cmp): the
// comparator parameter is a pointer to function and the argument the
// function itself (llvm SplitModule.cpp's BalancingQueueType,
// "no viable function for a call to priority_queue").
#include <cstdio>
#include <queue>
#include <utility>
#include <vector>
#include <type_traits>
namespace {
bool cmp(const std::pair<unsigned, unsigned> &A, const std::pair<unsigned, unsigned> &B) {
  if (A.second || B.second) return A.second > B.second;
  return A.first > B.first;
}
using Q = std::priority_queue<std::pair<unsigned, unsigned>, std::vector<std::pair<unsigned, unsigned>>, decltype(cmp) *>;
}
static_assert(std::is_same<decltype(cmp), bool(const std::pair<unsigned, unsigned> &, const std::pair<unsigned, unsigned> &)>::value, "the function type");
int main() {
  Q q(cmp);
  q.push({1, 5}); q.push({2, 3}); q.push({3, 9});
  while (!q.empty()) { std::printf("%u:%u ", q.top().first, q.top().second); q.pop(); }
  std::printf("\n");
}
