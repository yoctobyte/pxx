#include <cstdio>
// a GNU attribute after a virt-specifier (clang Decl.h:
// SourceRange getSourceRange () const override LLVM_READONLY { ... })
struct B { virtual int f() const { return 1; } virtual int g() const = 0; virtual ~B() {} };
struct D final : B {
  int f() const override __attribute__((__pure__)) { return 2; }
  int g() const final __attribute__((pure)) __attribute__((__used__)) { return 3; }
};
int main() { D d; const B &b = d; std::printf("%d %d\n", b.f(), b.g()); }
