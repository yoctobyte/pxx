#include <cstdio>
#include <limits>
// a static constexpr auto member named through an object before sema
// reached the member (llvm CoverageMappingTest's
// TheBuilder.NumTestVectors < TheBuilder.HardMaxTVs: int < auto)
struct B;
int early(const B &b);
struct B {
  int Num = 15;
  static constexpr auto Max = std::numeric_limits<decltype(Num)>::max();
};
int main() { B b; std::printf("%d\n", early(b)); }
int early(const B &b) { return b.Num < b.Max; }
