// Three lookups llvm's IR and DebugInfo headers hit:
// - a class derived from an explicit specialization (H<V>, the primary
//   only declared) names the specialization's typedefs, not the
//   primary's: GraphTraits<DominatorTree *> : GraphTraits<DomTreeNode *>
//   and its nodes_iterator (Dominators.h), GraphTraits<ValueInfo>'s
//   NodeRef (ModuleSummaryIndex.h);
// - an array bound in a template argument names a static member of the
//   class it is written in: ArrayRef<OperandType[MaxOperands]>
//   (DWARFCFIProgram.h);
// - `C::Flags::None` with a field Flags hiding the enum Flags: before ::
//   only types and namespaces are found (GSYM CallSiteInfo.h).
#include <cstdio>
template <class G> struct H;
struct V { int x; };
struct I { V root; };
template <> struct H<V> { typedef V NodeRef; static int get(NodeRef n) { return n.x; } };
template <> struct H<I *> : public H<V> {
  static NodeRef getEntryNode(I *i) { return i->root; }
};
struct D : H<V> { static NodeRef f() { return {3}; } };
template <class T> struct AR { const T *p; unsigned n; };
struct C {
  static constexpr unsigned MaxOperands = 3;
  enum OT { A, B };
  static AR<OT[MaxOperands]> get();
};
AR<C::OT[C::MaxOperands]> C::get() { static const OT t[2][3] = {{A, B, A}, {B, B, A}}; return {t, 2}; }
struct F {
  enum Flags : unsigned char { None = 0, X = 1, Y = 2 };
  unsigned char Flags = F::Flags::Y;
  int g() const { return Flags | F::Flags::X; }
};
int main() {
  I i{{5}}; F f;
  auto r = C::get();
  std::printf("%d %d %u %d %zu %d %d\n", H<I *>::get(H<I *>::getEntryNode(&i)), D::f().x,
              r.n, r.p[1][0], sizeof(r.p[0]), f.Flags, f.g());
}
