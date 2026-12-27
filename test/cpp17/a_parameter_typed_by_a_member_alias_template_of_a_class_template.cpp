#include <cstdio>
#include <type_traits>
// a parameter typed by a member alias template of a class template, the
// argument a derived class pointer (clang DynamicRecursiveASTVisitor.h:
// template <typename ASTNode> using MaybeConst = std::conditional_t<IsConst,
// const ASTNode, ASTNode>; virtual bool TraverseStmt (MaybeConst<Stmt> *S))
struct Stmt { int k = 1; };
struct Expr : Stmt { int e = 40; };
template <bool IsConst> class VisitorBase {
public:
  template <typename ASTNode> using MaybeConst = std::conditional_t<IsConst, const ASTNode, ASTNode>;
  virtual ~VisitorBase() = default;
  virtual bool TraverseStmt(MaybeConst<Stmt> *S) { seen += S->k; return true; }
  int seen = 0;
};
using Visitor = VisitorBase<false>;
extern template class VisitorBase<false>;
class Names : public Visitor {
public:
  static int collect(const Expr *From) {
    Names Impl;
    Impl.TraverseStmt(const_cast<Expr *>(From));
    return Impl.seen + From->e + 1;
  }
};
template class VisitorBase<false>;
int main() { Expr e; std::printf("%d\n", Names::collect(&e)); }
