#include <vector>
#include <memory>
#include <functional>
#include <utility>
#include <cstdio>
struct F { virtual ~F() {} int v = 7; };
using CB = std::function<int(const std::vector<int> &, int)>;
int run(std::vector<std::pair<std::unique_ptr<F>, CB>> &acts, std::unique_ptr<F> a, CB cb) {
  acts.emplace_back(std::move(a), std::move(cb));
  auto &b = acts.back();
  return b.first->v + b.second(std::vector<int>{1, 2}, 3);
}
int main() {
  std::vector<std::pair<std::unique_ptr<F>, CB>> acts;
  std::printf("%d\n", run(acts, std::make_unique<F>(), [](const std::vector<int> &v, int k) { return (int)v.size() + k; }));
  return 0;
}
