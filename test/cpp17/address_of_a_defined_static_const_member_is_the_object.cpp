// The address of a static const integral member defined in this unit
// (`const char Proxy::ID = 0;`) is the object's, not a temporary
// holding its value: llvm's RTTIExtends compares `&ThisT::ID` across
// units (isa<vfs::ProxyFileSystem>).
#include <cstdio>
struct RTTIRoot {
  virtual ~RTTIRoot() = default;
  static const void *classID() { return &ID; }
  virtual const void *dynamicClassID() const = 0;
  virtual bool isA(const void *const ClassID) const { return ClassID == classID(); }
  template <typename... QueryTs> bool isA() const { return (isA(QueryTs::classID()) || ...); }
  static char ID;
};
char RTTIRoot::ID = 0;
template <typename ThisT, typename ParentT> class RTTIExtends : public ParentT {
public:
  using ParentT::isA;
  using ParentT::ParentT;
  static const void *classID() { return &ThisT::ID; }
  const void *dynamicClassID() const override { return &ThisT::ID; }
  bool isA(const void *const ClassID) const override { return ClassID == classID() || ParentT::isA(ClassID); }
  static bool classof(const RTTIRoot *R) { return R->isA<ThisT>(); }
};
struct FS : RTTIExtends<FS, RTTIRoot> { static const char ID; int k = 0; };
const char FS::ID = 0;
struct Proxy : RTTIExtends<Proxy, FS> { static const char ID; };
const char Proxy::ID = 0;
struct Overlay : RTTIExtends<Overlay, FS> { static const char ID; };
const char Overlay::ID = 0;
int main() {
  Proxy p; Overlay o; FS *a = &p, *b = &o;
  std::printf("%d %d %d %d %d\n", (int)Proxy::classof(a), (int)Overlay::classof(a), (int)Overlay::classof(b), (int)FS::classof(b), (int)a->isA<Proxy, Overlay>());
}
