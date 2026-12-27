#include <cstdio>
#include <cstddef>
// a placement new in a member function finds the allocated class's
// operator new or the global one, not the enclosing class's (clang
// DeclTemplate.cpp: `new (C) Common` in FunctionTemplateDecl::newCommon,
// Decl declaring its own operator new (size_t, const ASTContext &, ...))
struct Ctx { char buf[64]; std::size_t used = 0; };
inline void *operator new(std::size_t n, const Ctx &c, std::size_t align = 8) {
  Ctx &m = const_cast<Ctx &>(c);
  void *p = m.buf + m.used; m.used += (n + align - 1) / align * align; return p;
}
struct Decl {
  int k = 3;
  static void *operator new(std::size_t n, const Ctx &c, int dc, std::size_t extra = 0) { return ::operator new(n + extra, c); }
};
struct FTD : Decl {
  struct Common { int a = 39; };
  Common *newCommon(Ctx &C) const { return new (C) Common; }
};
int main() {
  Ctx c;
  FTD f;
  FTD::Common *p = f.newCommon(c);
  std::printf("%d %zu\n", p->a + f.k, c.used);
}
