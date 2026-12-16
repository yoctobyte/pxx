#include <cstdio>
#include <utility>
#include <vector>
#include <tuple>
#include <optional>
int main() {
  int a = 1, b = 2, c = 3;
  for (auto &[s, v] : {std::pair{"x", a}, {"y", b}, {"z", c}}) std::printf("%s%d ", s, v);
  auto p = std::pair{1, 2.5};
  auto t = std::tuple{1, 'c', 3.5};
  auto o = std::optional{7};
  std::vector<int> src{5, 6, 7};
  auto vi = std::vector{1, 2, 3};
  auto vc = std::vector{src.begin(), src.end()};
  auto cp = std::pair{p};
  std::printf("%d %.1f %c %d %zu %zu %d\n", p.first, std::get<2>(t), std::get<1>(t), *o, vi.size(), vc.size(), cp.first);
  std::printf("%d\n", (int)std::is_same<decltype(vc), std::vector<std::vector<int>::iterator>>::value);
}
