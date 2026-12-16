#include <cstdio>
struct E {
  int v;
  E(int x) : v(x) {}
  E(const E &) = delete;
  E(E &&o) : v(o.v + 100) { o.v = 0; }
  static struct S success();
};
struct S final : E { S() : E(7) {} };
S E::success() { return S(); }
E pick(bool b) { return b ? E(1) : E::success(); }
E pick2(bool b) { S s; return b ? E(2) : static_cast<S &&>(s); }
int main() { std::printf("%d %d %d\n", pick(true).v, pick(false).v, pick2(false).v); }
