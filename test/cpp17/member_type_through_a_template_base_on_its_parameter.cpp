// a name a class finds in its base, where the base is a specialization of
// a template that derives from its own type parameter (llvm's
// `class OverlayFileSystem : public RTTIExtends<OverlayFileSystem, FileSystem>`
// naming FileSystem::PrintType in a member's parameter list): the parser
// searched the primary template standing in for the specialization but
// skipped its base P, so PrintType was no type ("expected `)`")
#include <cstdio>
struct Root { virtual ~Root() {} int r = 7; };
template <typename ThisT, typename ParentT, typename... ParentTs>
class RTTIExtends : public ParentT, public ParentTs... { public: using ParentT::ParentT; };
class FS : public RTTIExtends<FS, Root> {
public:
  enum class PrintType { Summary, Contents };
  using Count = unsigned;
  virtual int printImpl(PrintType T, Count L) const { return 1; }
};
class OFS : public RTTIExtends<OFS, FS> {
protected:
  int printImpl(PrintType T, Count L) const override { return 2 + (int)T + (int)L; }
public:
  int go() const { return printImpl(PrintType::Contents, 10); }
};
template <typename P> struct E : P { };
template <typename P> struct E2 : E<P> { };
struct Base { struct In { int v = 40; }; };
struct O : E2<Base> { int f(In i) { return i.v; } };
int main() {
  OFS o; O p;
  std::printf("%d %d %d\n", o.go(), p.f(O::In()), o.r);
  return 0;
}
