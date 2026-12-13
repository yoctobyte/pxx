// a const member function's trailing return type names a member through
// the implicit this: the member is const there. In an unevaluated operand
// a field took its declared type, and in the trailing return type `this`
// was not the function's, so the non-const overload won (std::map's
// `find (const _Kt &) const -> decltype (_M_t._M_find_tr (__x))` was an
// iterator: "no viable function for a call to _Rb_tree_iterator", llvm
// VirtualFileSystem.cpp's map with std::less<>)
#include <cstdio>
#include <map>
#include <string>
#include <string_view>
struct It { int k; };
struct CIt { int k; };
struct Tree {
  It f(int) { return It{1}; }
  CIt f(int) const { return CIt{2}; }
};
struct M {
  Tree t;
  mutable Tree mt;
  auto g(int x) const -> decltype(t.f(x)) { return t.f(x); }
  auto h(int x) -> decltype(t.f(x)) { return t.f(x); }
  auto m(int x) const -> decltype(mt.f(x)) { return mt.f(x); }
};
int main() {
  M m; const M &c = m;
  std::map<std::string, int, std::less<>> e{{"a", 7}};
  const auto &ce = e;
  auto i = ce.find(std::string_view("a"));
  std::printf("%d %d %d %d %d\n", c.g(0).k, m.h(0).k, c.m(0).k, i->second, ce.find(std::string_view("z")) == ce.end());
  return 0;
}
