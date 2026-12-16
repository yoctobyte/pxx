#include <cstdio>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>
template <class V, class... Its> struct It {
  static constexpr bool ByValue = !(std::is_reference_v<decltype(*std::declval<Its>())> && ...);
  static constexpr bool R0 = (std::is_reference_v<decltype(*std::declval<Its>())> && ...);
  using handle_type = std::conditional_t<ByValue, std::optional<V>, V *>;
  void show() const { std::printf("%d %d %zu %d\n", (int)ByValue, (int)R0, sizeof(handle_type), (int)std::is_pointer<handle_type>::value); }
};
template <class... Its> constexpr bool fr() { return (std::is_reference_v<decltype(*std::declval<Its>())> && ...); }
int main() {
  It<int, std::vector<int>::iterator> a; a.show();
  It<int, int *, int *> b; b.show();
  std::printf("%d %d\n", (int)fr<std::vector<int>::iterator>(), (int)std::is_reference_v<decltype(*std::declval<std::vector<int>::iterator>())>);
}
