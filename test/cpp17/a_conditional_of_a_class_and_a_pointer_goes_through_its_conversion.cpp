#include <cstdio>
struct FE { int id; };
struct Ref {
  FE *p;
  Ref(FE &e) : p(&e) {}
  operator const FE *() const { return p; }
};
struct Opt { Ref r; Ref &operator*() { return r; } };
static FE g{42};
int f(bool b) {
  Opt o{Ref(g)};
  const FE *x = b ? *o : static_cast<FE *>(nullptr);
  return x ? x->id : -1;
}
int main() {
  Ref r(g);
  const FE *y = false ? r : static_cast<FE *>(nullptr);
  auto z = true ? r : static_cast<FE *>(nullptr);
  std::printf("%d %d %d %d\n", f(true), f(false), y ? 1 : 0, z->id);
}
