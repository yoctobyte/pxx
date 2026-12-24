// An explicit specialization of a member class of a class template's
// instance (`template <> class Proxy<LAM, Fn>::Result { ... }`, also through
// an alias of the instance) replaces the member the instance had from the
// primary: it was "redefinition of Result" (llvm LoopAnalysisManager.h:90,
// `template <> class LoopAnalysisManagerFunctionProxy::Result`, and
// CGSCCPassManager.h:174).
#include <cstdio>
template <class AM, class IR> struct Proxy {
  class Result { public: explicit Result(AM &a) : a(&a) {} int which() { return 1; } AM *a; };
  Result run(AM &a) { return Result(a); }
};
struct LAM {}; struct Fn {}; struct Mod {}; struct Other {};
using LProxy = Proxy<LAM, Fn>;
template <> class LProxy::Result {
public: explicit Result(LAM &a) : a(&a) {} int which() { return 2; } LAM *a;
};
template <> class Proxy<Other, Mod>::Result {
public: explicit Result(Other &) {} int which() { return 3; }
};
int main() {
  LAM l; Other o;
  LProxy p; Proxy<Other, Fn> q; Proxy<Other, Mod> r;
  std::printf("%d %d %d\n", p.run(l).which(), q.run(o).which(), r.run(o).which());
}
