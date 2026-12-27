#include <cstdio>
// a base template named by its injected class name from a member of the
// derived class, the base having a variadic constructor template (clang
// DeclOpenMP.cpp: OMPDeclarativeDirective::createDirective<...> (...))
#include <utility>
namespace c {
struct Decl { int k; enum Kind { A, B }; Decl(Kind q, int *dc, int l) : k(q + l) {} virtual ~Decl() {} };
template <typename U> class Dir : public U {
protected:
  template <typename... Params> Dir(Params &&...P) : U(std::forward<Params>(P)...) {}
  template <typename T, typename... Params> static T *make(int v, Params &&...P) { T *t = new T(std::forward<Params>(P)...); t->n = v; return t; }
};
class TP final : public Dir<Decl> {
  friend class Dir<Decl>;
  TP(int *dc = nullptr, int l = 0) : Dir<Decl>(B, dc, l) {}
public:
  int n = 0;
  static TP *Create(int v, int l);
};
}
using namespace c;
TP *TP::Create(int v, int l) {
  auto *D = Dir::make<TP>(v, nullptr, l);
  return D;
}
int main() { TP *p = TP::Create(39, 2); std::printf("%d\n", p->n + p->k); delete p; }
