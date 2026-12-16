#include <array>
#include <cstdio>
struct Sem { unsigned precision; unsigned sizeInBits; };
constexpr Sem semS = {24, 32};
template <int N> struct W { static constexpr int v = N; };
template <const Sem &S> void f() {
  constexpr unsigned tb = S.precision - 1;
  std::printf("%u %d %d %zu\n", tb, W<S.precision>::v, W<tb>::v, std::array<int, tb>().size());
}
template <const Sem *S> void g() { std::printf("%d\n", W<S->sizeInBits>::v); }
int main() { f<semS>(); g<&semS>(); std::printf("%d\n", W<semS.precision>::v); }
