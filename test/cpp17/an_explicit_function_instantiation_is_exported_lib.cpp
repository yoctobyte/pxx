// `template int twice<S> (int);` names its template argument only in the
// explicit arguments: nothing was deduced from the type, so pxx emitted
// nothing (llvm TableGen's optimizeRules<GroupMatcher>, undefined in the
// llvm-tblgen link). Also: every virtual declared in its class and
// defined inline out of it is weak, not only the would-be key function
// (llvm DemangleTests' OutputBuffer::printRight in a vtable).
namespace ns {
struct S { static const int k = 3; };
template <class T> int twice(int n) { return 2 * n + T::k; }
template int twice<S>(int);
struct Node { int v; };
class OB { public: virtual ~OB() {} virtual int left(const Node &N); virtual int right(const Node &N); };
inline int OB::left(const Node &N) { return N.v; }
inline int OB::right(const Node &N) { return 10 * N.v; }
}
int use() { ns::OB b; ns::Node n{2}; return b.left(n) + b.right(n); }
