#include <cstdio>
// a member defined out of line under other parameter names (Const for
// the class's C) constructs a class template from *this, Const its
// argument; the constructor takes the class's specialization by
// reference (clang DynamicRecursiveASTVisitor.cpp: Impl<Const> (*this)
// in DynamicRecursiveASTVisitorBase<Const>::Function)
template <typename D> struct RAV { bool TraverseAST(int &n) { n += 1; return static_cast<D *>(this)->post(n); } };
template <bool C> class Base;
namespace {
template <bool Const> struct Impl : RAV<Impl<Const>> {
  Base<Const> &Visitor;
  Impl(Base<Const> &Visitor) : Visitor(Visitor) {}
  bool post(int &n);
};
}
template <bool C> class Base {
public:
  int seen = 40;
  virtual ~Base() = default;
  virtual bool TraverseAST(int &n);
};
template <bool Const> bool Impl<Const>::post(int &n) { n += Visitor.seen; return true; }
template <bool Const> bool Base<Const>::TraverseAST(int &n) {
  return Impl<Const>(*this).RAV<Impl<Const>>::TraverseAST(n);
}
template class Base<false>;
int main() { Base<false> b; int n = 1; b.TraverseAST(n); std::printf("%d\n", n); }
