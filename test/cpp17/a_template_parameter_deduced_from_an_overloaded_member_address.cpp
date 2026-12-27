#include <cstdio>
// a template parameter deduced from the address of an overloaded member
// function, the parameter's function type choosing the overload (clang
// Stmt.cpp: is_good (implements_children (&WhileStmt::children)), children
// () and children () const; [temp.deduct.call]/6)
struct R { int v; };
struct Stmt { R children() { return {0}; } };
struct While : Stmt {
  R children() { return {1}; }
  const R children() const { return {2}; }
};
namespace {
struct good { int g = 7; };
struct bad {};
static good is_good(good x) { return x; }
typedef R children_t();
template <class T> good implements_children(children_t T::*) { return good(); }
static bad implements_children(children_t Stmt::*) { return bad(); }
}
int main() {
  good g = is_good(implements_children(&While::children));
  While w;
  R (While::*pm)() = &While::children;
  std::printf("%d %d\n", g.g, (w.*pm)().v);
}
