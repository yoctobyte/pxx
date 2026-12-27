#include <cstdio>
// a using-declaration of a base's operator= brings the base's implicit
// copy and move assignments (llvm SymbolStringPool.h:
// NonOwningSymbolStringPtr's `using SymbolStringPtrBase::operator=;`,
// then `ANP2 = A;` with A a SymbolStringPtr)
struct Base { int p = 0; Base() = default; explicit Base(int v) : p(v) {} };
struct Owning : Base { explicit Owning(int v) : Base(v) {} };
struct NonOwning : Base {
  NonOwning() = default;
  using Base::operator=;
};
int main() {
  Owning a(7), b(9);
  NonOwning n, m;
  n = a;
  m = n;
  std::printf("%d %d", n.p, m.p);
  n = static_cast<Base &&>(b);
  std::printf(" %d\n", n.p);
}
