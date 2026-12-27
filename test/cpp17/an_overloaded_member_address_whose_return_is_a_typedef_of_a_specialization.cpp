#include <cstdio>
// an overloaded member's address against `children_t T::*`, the function
// type's return a typedef of a class template specialization (clang
// Stmt.cpp: typedef Stmt::child_range children_t (); child_range being
// llvm::iterator_range<StmtIterator>)
template <class X> struct range { X v; };
struct Stmt { typedef range<int> child_range; typedef range<long> const_child_range;
              child_range children() { return {0}; } };
struct While : Stmt {
  child_range children() { return {1}; }
  const_child_range children() const { return {2}; }
};
namespace {
struct good { int g = 7; };
struct bad {};
static good is_good(good x) { return x; }
typedef Stmt::child_range children_t();
template <class T> good implements_children(children_t T::*) { return good(); }
static bad implements_children(children_t Stmt::*) { return bad(); }
}
int main() {
  good g = is_good(implements_children(&While::children));
  While w;
  std::printf("%d %d %ld\n", g.g, w.children().v, static_cast<const While &>(w).children().v);
}
