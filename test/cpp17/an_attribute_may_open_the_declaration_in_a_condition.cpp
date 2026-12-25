// [stmt.pre]: a condition's declaration may start with attributes
// (llvm EarlyCSE.cpp, `if ([[maybe_unused]] auto *CI = dyn_cast<...> (&Inst))`).
#include <cstdio>
struct B { virtual ~B() {} int v = 3; };
struct D : B { int w = 4; };
int main() {
  D d; B *b = &d;
  int r = 0;
  if ([[maybe_unused]] auto *p = dynamic_cast<D *>(b)) r += p->w;
  while ([[maybe_unused]] int k = r - 4) r = 4;
  switch ([[maybe_unused]] int s = r) { case 4: r += 10; break; default: break; }
  std::printf("%d\n", r);
}
