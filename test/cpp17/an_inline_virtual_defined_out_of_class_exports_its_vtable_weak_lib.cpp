// The class's first virtual is declared plainly in the class and defined
// `inline` later (llvm's OutputBuffer::printLeft in ItaniumDemangle.h).
// The _main unit sees only the class, takes it for the key function and
// names the vtable and the function as another unit's; this unit has the
// definition and must export both, weak (g++: comdat). Kept static,
// llvm DemangleTests had undefined references to OutputBuffer's vtable.
namespace ns {
struct Node { int v; };
class OB { public: virtual ~OB() {} virtual void printLeft(const Node &N); int x = 0; };
inline void OB::printLeft(const Node &N) { x += N.v; }
}
int use() { ns::OB b; ns::Node n{3}; b.printLeft(n); return b.x; }
