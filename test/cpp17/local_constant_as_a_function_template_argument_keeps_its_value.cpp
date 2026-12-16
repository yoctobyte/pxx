#include <cstdio>
#include <tuple>
template <int I> int f() { return I; }
template <int I, class T> int g(const T &t) { return I * 100 + t; }
template <int I> struct S { static constexpr int v = I; };
constexpr bool yes() { return true; }
constexpr int G = 3;
int main() {
  constexpr int M = 2;
  const int C = 4;
  std::printf("%d %d %d %d %d %d\n", f<M>(), g<M>(5), S<M>::v, g<G>(1), g<C>(1), f<C>());
  const std::tuple<int, int, int> T[] = {std::make_tuple(10, 20, 30), std::make_tuple(11, 21, 31)};
  for (const auto &P : T) {
    constexpr int N = yes() ? 1 : 2;
    std::printf("%d %d\n", std::get<N>(P), std::get<M>(P));
  }
}
