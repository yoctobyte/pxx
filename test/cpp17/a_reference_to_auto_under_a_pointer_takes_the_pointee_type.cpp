// auto *&e = m[k] (and auto *const &, auto *&&): auto is the pointee type,
// e a reference to the element. It stayed a reference to `auto *`, and llvm
// Metadata.cpp's `auto *&Entry = Store[MD]; replaceAllUsesWith (Entry)`
// found no replaceAllUsesWith (Value *).
#include <cstdio>
#include <map>
struct V { int k = 1; void rauw(V *v) { k += v->k * 10; } };
struct MAV : V {
  int go(std::map<int, MAV *> &S) {
    auto *&E = S[1];
    if (E) rauw(E);
    E = this;
    return k;
  }
};
MAV *make() { static MAV m; m.k = 7; return &m; }
int f(V *v) { return v->k; }
int main() {
  std::map<int, MAV *> S;
  MAV a, b;
  S[1] = &b; b.k = 3;
  int r = a.go(S);
  auto *const &c = S[1];
  auto *&&t = make();
  const auto *&q = *new const MAV *(&b);
  std::printf("%d %d %d %d %d\n", r, S[1] == &a, f(c), f(t), q->k);
}
