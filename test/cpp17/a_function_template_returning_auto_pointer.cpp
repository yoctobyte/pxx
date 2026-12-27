#include <cstdio>
// a function template returning `auto *`, its body deduced on use
// (clang ASTContext.cpp: template <class T> static auto *getCommonSizeExpr
// (ASTContext &Ctx, T *X, T *Y), its result passed as an Expr *)
struct E { int v; };
struct A { E e; E *getSizeExpr() const { return const_cast<E *>(&e); } };
template <class T> static auto *common(T *X, T *Y) {
  return X->getSizeExpr() ? X->getSizeExpr() : Y->getSizeExpr();
}
template <class T> const auto *first(T *X) { return X->getSizeExpr(); }
static int take(E *e, int k) { return e->v + k; }
static int look(const E *e) { return e->v; }
static int look(E *e) { return -1; }
struct C { int f(E *e, int k) const { return take(e, k); } };
int main() {
  A a{{40}}, b{{1}};
  C c;
  const auto *pa = &a, *pb = &b;
  std::printf("%d %d\n", c.f(common(pa, pb), 2), look(first(pb)));
}
