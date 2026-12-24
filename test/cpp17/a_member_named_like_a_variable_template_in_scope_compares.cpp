// `obj.m < x` where the enclosing namespace has a variable template m: m is
// the object's member, a less-than (llvm DataLayout.cpp `LHS.BitWidth <
// RHSBitWidth` with llvm::BitWidth in scope: "expected >").
#include <cstdio>
namespace n {
template <typename E, typename = void> constexpr unsigned BitWidth = 8;
struct Spec { unsigned BitWidth; };
struct Less { bool operator()(const Spec &L, unsigned R) const { return L.BitWidth < R; } };
template <class T> bool f(const T &t, unsigned r) { return t.BitWidth < r; }
}
int main() { n::Spec s{3}; n::Spec *p = &s; std::printf("%d %d %d %u\n", n::Less()(s, 5), n::f(s, 2), p->BitWidth < 4, n::BitWidth<int>); }
