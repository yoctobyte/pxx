#include <cstdio>
#include <type_traits>
#include <utility>
template <typename... AP> void z(AP &&...ap) {
  std::printf("%zu %zu %zu %zu\n", sizeof...(ap), std::integral_constant<size_t, sizeof...(ap)>::value,
              std::integral_constant<size_t, sizeof...(ap) - 1>::value, std::make_index_sequence<sizeof...(AP) - 1>::size());
}
int main() { int a = 0, b = 0; z(a, b, 3); }
