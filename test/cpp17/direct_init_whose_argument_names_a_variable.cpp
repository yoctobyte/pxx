// `T x (U (), v)`: `U ()` could start a parameter list (a parameter of
// function type), but `v` is a variable, and no parameter starts with a
// value: the parentheses are an initializer ([dcl.ambig.res]). cmake
// cmQtAutoGenInitializer.cxx's `std::pair<IntegerVersion, unsigned> res
// (IntegerVersion (), toUInt (...))` was "expected a parameter type".
// A real declaration still declares a function.
#include <cstdio>
#include <utility>
struct V { int a = 4; };
std::pair<V, int> make(V (*)(), int);
V mk() { return V{9}; }
std::pair<V, int> make(V (*f)(), int n) { return {f(), n}; }
int main() {
  auto toU = [](int x) { return (unsigned)x * 2; };
  std::pair<V, unsigned> res(V(), toU(3));
  int k = 7;
  std::pair<V, int> r2(V(), k);
  std::pair<V, int> fdecl(V (*)(), int);   // a function declaration
  std::printf("%d %u %d %d\n", res.first.a, res.second, r2.second, make(mk, 5).first.a);
  return 0;
}
