// `MachineDominatorTree::VerificationLevel::Basic`: an enumeration member of
// a class template base, named through the derived class, qualifies its
// enumerator (llvm MachineDominators.cpp).
#include <cstdio>
template <typename N, bool P> class DTB {
public:
  enum class VerificationLevel { Fast, Basic, Full };
  enum Plain { PA = 4, PB = 9 };
  bool verify(VerificationLevel V = VerificationLevel::Full) const { return V == VerificationLevel::Basic; }
};
template <typename N> using DomTreeBase = DTB<N, false>;
struct MBB {};
class MDT : public DomTreeBase<MBB> { public: MDT() = default; };
int main() {
  MDT d; MDT *p = &d;
  std::printf("%d %d %d\n", (int)p->verify(MDT::VerificationLevel::Basic), (int)d.verify(), (int)MDT::Plain::PB);
}
