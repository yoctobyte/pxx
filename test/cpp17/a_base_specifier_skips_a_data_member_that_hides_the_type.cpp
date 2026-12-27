#include <cstdio>
// a base specifier names a type a data member of the same name hides
// (clang DeclCXX.h: struct DefinitionData *DefinitionData; then struct
// LambdaDefinitionData : public DefinitionData)
struct R {
  struct D { int a = 4; };
  struct D *D;
  struct L : public D { int b = 5; };
  int get() const { L l; return l.a * 10 + l.b; }
};
int main() { R r; r.D = nullptr; std::printf("%d %d\n", r.get(), r.D == nullptr); }
