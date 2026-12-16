#include <cstdio>
#include <tuple>
#include <utility>
#include <vector>
template <typename... A, size_t... I> int last(std::tuple<A...> t, std::index_sequence<I...>) {
  constexpr auto O = std::tuple_size<decltype(t)>::value - 1;
  return std::get<O>(t)((int)std::get<I>(t).size()...);
}
template <typename... A, size_t... I> int only_idx(std::index_sequence<I...>) { return (int)sizeof...(I); }
template <typename... AP> int zip(AP &&...ap) { return last(std::forward_as_tuple(ap...), std::make_index_sequence<sizeof...(ap) - 1>{}); }
int main() {
  std::vector<int> a{1, 2}, b{3};
  std::printf("%d %d\n", zip(a, b, [](int x, int y) { return x * 10 + y; }),
              only_idx(std::index_sequence<1, 2, 3>{}));
}
