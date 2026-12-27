#include <cstdio>
#include <string>
#include <variant>
// std::visit over a variant of more than 11 alternatives takes the jump
// table (_Multi_array<...>::_M_access) (llvm OpenMPDecompositionTest)
template <int N> struct A { int v = N; };
using V = std::variant<A<0>, A<1>, A<2>, A<3>, A<4>, A<5>, A<6>, A<7>, A<8>, A<9>, A<10>, A<11>, A<12>>;
int main() {
  V x = A<12>{}, y = A<3>{};
  int a = std::visit([](const auto &t) { return t.v; }, x);
  std::string s = std::visit([](const auto &t) { return std::to_string(t.v * 2); }, y);
  std::printf("%d %s\n", a, s.c_str());
}
