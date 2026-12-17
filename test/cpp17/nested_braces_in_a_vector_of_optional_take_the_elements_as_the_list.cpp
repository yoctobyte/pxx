// std::vector<std::optional<int>> v = {{1, 2, std::nullopt}}: no
// optional<int> is made from {1, 2, nullopt}, so the initializer-list
// constructor of the outer list is not viable and the inner braces are
// its argument ([over.match.list]). initializer_list's E was kept as the
// template-id optional<int>, the nested element went unchecked
// (nlohmann unit-conversions2).
#include <cstdio>
#include <optional>
#include <vector>
#include <string>
struct P { int a, b; };
int main() {
  std::vector<std::optional<int>> v = {{1, 2, std::nullopt}};
  std::vector<int> w = {{1, 2, 3}};
  std::printf("%zu %d %d %d %zu\n", v.size(), *v[0], *v[1], (int)v[2].has_value(), w.size());
}
