#include <cstdio>
#include <limits>
#include <variant>
// an overload candidate taking a variant makes its alternatives' traits
// asked first (in a probe); the default member initializers of one are
// still analysed for the real object later (llvm HLSLRootSignatureDumpTest:
// OS << Clause, then StaticSampler's NSDMIs were all "unbound")
namespace a {
namespace d { enum class F { X = 3, Y }; }
namespace b {
struct C { int n = 1; };
struct S {
  d::F f = d::F::Y;
  float m = std::numeric_limits<float>::max();
  int k = 5;
};
using E = std::variant<C, S>;
int put(const E &) { return 100; }
int put(const C &c) { return c.n; }
}
}
using namespace a::b;
int main() {
  C c;
  int r = put(c);
  S s;
  std::printf("%d %d\n", r, (int)s.f * 10 + s.k + (s.m > 1e38f));
}
