#include <cstdio>
// T x (U (const_cast<P *> (p))): a variable initialized by a cast, not a
// function declaration (clang DeclBase.cpp: RecordDecl::field_iterator FI
// (DeclContext::decl_iterator (const_cast<FieldDecl *> (FD)));)
struct F { int v; };
struct It { F *p; explicit It(F *q) : p(q) {} };
struct FIt { It i; explicit FIt(It j) : i(j) {} int get() const { return i.p->v; } };
int main() {
  const F f{42};
  const F *fd = &f;
  FIt fi(It(const_cast<F *>(fd)));
  std::printf("%d\n", fi.get());
}
