// A pack expansion whose pattern is a member of each element of a type pack
// (`Ms::Tag...`) expands to one argument per element. A recursive member
// template then picks its one-argument partial specialization at the end
// (the shape of llvm's PointerSumTypeHelper::Min).
#include <cstdio>
#include <cstdint>
#include <type_traits>
template <uintptr_t N> struct M { enum { Tag = N }; static constexpr int Twice = 2 * N; };
template <typename... Ms> struct H : Ms... {
  template <uintptr_t V, uintptr_t... Vs>
  struct Min : std::integral_constant<uintptr_t, (V < Min<Vs...>::value ? V : Min<Vs...>::value)> {};
  template <uintptr_t V> struct Min<V> : std::integral_constant<uintptr_t, V> {};
  constexpr static uintptr_t MinTag = Min<Ms::Tag...>::value;
  enum { MinTwice = Min<Ms::Twice...>::value };
};
int main() {
  std::printf("%lu %lu %d\n", (unsigned long)H<M<3>, M<1>, M<2>>::MinTag, (unsigned long)H<M<5>>::MinTag,
              (int)H<M<4>, M<6>>::MinTwice);
}
