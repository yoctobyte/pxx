#include <cstdio>
#include <memory>
#include <map>
// `B b(std::unique_ptr<M>(unwrap(m)));`: unwrap(m) with m no type is an
// expression, so b is a variable, not a function (llvm
// ExecutionEngineBindings' EngineBuilder builder(std::unique_ptr<Module>
// (unwrap(M)))); and an attribute on a range-for declaration
struct Mod { int v = 7; };
static Mod *unwrap(void *p) { return static_cast<Mod *>(p); }
struct Builder {
  std::unique_ptr<Mod> m;
  explicit Builder(std::unique_ptr<Mod> x) : m(std::move(x)) {}
};
int main() {
  void *M = new Mod;
  Builder builder(std::unique_ptr<Mod>(unwrap(M)));
  std::map<int, int> t{{1, 2}, {3, 4}};
  int s = 0;
  for ([[maybe_unused]] auto [K, V] : t) s += K * V;
  std::printf("%d %d\n", builder.m->v, s);
}
