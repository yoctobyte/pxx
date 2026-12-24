// &Mod::items, overloaded on const, as the argument of a parameter
// `range<V> (Mod::*Iter) ()`: the overload of that type ([over.over]). The
// instance's body named the overload set again and took the const one, and
// `(M.*Iter) ()` was "no conversion from Mod" (llvm SymbolRewriter.cpp's
// PatternRewriteDescriptor<..., &Module::functions>).
#include <cstdio>
template <class T> struct range { T *b, *e; T *begin() const { return b; } T *end() const { return e; } };
struct Mod {
  int v[3] = {1, 2, 3};
  int *get(int i) const { return const_cast<int *>(&v[i]); }
  range<int> items() { return {v, v + 3}; }
  range<const int> items() const { return {v, v + 3}; }
};
template <int K, typename V, V *(Mod::*Get)(int) const, range<V> (Mod::*Iter)()>
struct Desc { bool run(Mod &M); };
template <int K, typename V, V *(Mod::*Get)(int) const, range<V> (Mod::*Iter)()>
bool Desc<K, V, Get, Iter>::run(Mod &M) {
  int s = 0;
  for (auto &c : (M.*Iter)()) { c += K; s += c; }
  return s == *(M.*Get)(0) + 33;
}
using D = Desc<10, int, &Mod::get, &Mod::items>;
int main() { Mod m; D d; bool ok = d.run(m); std::printf("%d %d %d\n", ok, m.v[0], m.v[2]); }
