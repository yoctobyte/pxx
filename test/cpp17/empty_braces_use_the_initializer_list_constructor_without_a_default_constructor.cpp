#include <cstdio>
#include <initializer_list>
struct V {
  int n;
  V(std::initializer_list<V> l) : n(100 + (int)l.size()) {}
  V(int x) : n(x) {}
  V(const V &o) : n(o.n) {}
};
struct W { int n; W() : n(1) {} W(std::initializer_list<int> l) : n(2) {} };
int main() {
  V a = {}; V b{}; V c = {{}}; V d = {{{}}}; V e = {{{3}}}; V f{3};
  W w = {}; W w2{};
  std::printf("%d %d %d %d %d %d %d %d\n", a.n, b.n, c.n, d.n, e.n, f.n, w.n, w2.n);
}
