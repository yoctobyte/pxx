// q (DT &, GD<typename DT::NodePtr, false> &, GD<typename DT::NodePtr, false> *)
// given nullptr: the third parameter has DT only in non-deduced contexts, so
// it deduces nothing and nullptr converts afterwards. The value argument
// made it count as deducible and deduction failed (llvm DomTreeBuilder::
// ApplyUpdates (*this, PreViewCFG, nullptr)).
#include <cstdio>
template <typename N, bool Inv> struct GD { int k = Inv ? 2 : 1; };
template <class DT> int q(DT &, GD<typename DT::NodePtr, false> &g, GD<typename DT::NodePtr, false> *p) { return g.k + (p ? 10 : 0); }
template <class DT> int r(DT &, typename DT::NodePtr *p) { return p ? 10 : 3; }
struct BB {};
struct E { using NodePtr = BB *; };
int main() { E e; GD<BB *, false> g; std::printf("%d %d %d\n", q(e, g, nullptr), q(e, g, &g), r(e, nullptr)); }
