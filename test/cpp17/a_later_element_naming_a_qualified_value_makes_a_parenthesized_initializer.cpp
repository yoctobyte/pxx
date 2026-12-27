#include <cstdio>
// a later element naming a qualified value makes the parenthesized list
// an initializer (llvm-jitlink: `ExecutorSymbolDef AbsDef (ExecutorAddr
// (Addr), JITSymbolFlags::Exported)`; VPlanTest: `V It (W<int *> (p),
// W<int *>::end (p))`)
struct Addr { long v; explicit Addr(long a) : v(a) {} };
struct Flags { enum F { None = 0, Exported = 4 }; };
struct Def { long a; int f; Def(Addr x, Flags::F y) : a(x.v), f(y) {} };
template <class T> struct W { T p; explicit W(T q) : p(q) {} static W end(T q) { return W(q + 1); } };
struct Range { long n; template <class I> Range(I b, I e) : n(e.p - b.p) {} };
namespace ns { int k = 3; }
struct Two { int a, b; Two(Addr x, int y) : a((int)x.v), b(y) {} };
int main() {
  long A = 40;
  Def d(Addr(A), Flags::Exported);
  int arr[4];
  int *p = arr;
  Range r(W<int *>(p), W<int *>::end(p));
  Two t(Addr(A), ns::k);
  std::printf("%ld %d %ld %d %d\n", d.a, d.f, r.n, t.a, t.b);
}
