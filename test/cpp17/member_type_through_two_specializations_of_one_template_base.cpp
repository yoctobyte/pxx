// a name found through one primary template standing in for two
// specializations on the same path: llvm's
// `class TracingFileSystem : RTTIExtends<TracingFileSystem, ProxyFileSystem>`
// with `ProxyFileSystem : RTTIExtends<ProxyFileSystem, FileSystem>` names
// FileSystem::PrintType (VirtualFileSystem.h:1207). The lookup searched
// RTTIExtends's scope once per lookup and skipped the second visit, for
// <ProxyFileSystem, FileSystem>, so PrintType was no type.
#include <cstdio>
struct Root { virtual ~Root() {} };
template <typename ThisT, typename ParentT, typename... ParentTs>
class RTTIExtends : public ParentT, public ParentTs... { public: using ParentT::ParentT; };
class FS : public RTTIExtends<FS, Root> {
public:
  enum class PrintType { Summary, Contents };
  using Level = unsigned;
  virtual int printImpl(PrintType T, Level L) const { return 1; }
};
class Proxy : public RTTIExtends<Proxy, FS> {
public:
  int printImpl(PrintType T, Level L) const override { return 2; }
};
class Tracing final : public RTTIExtends<Tracing, Proxy> {
protected:
  int printImpl(PrintType T, Level L) const override { return 3 + (int)T + (int)L; }
public:
  int go() const { return printImpl(PrintType::Contents, 10); }
};
int main() {
  Tracing t; Proxy p;
  const FS &f = t;
  std::printf("%d %d %d\n", t.go(), p.printImpl(FS::PrintType::Summary, 0), f.printImpl(FS::PrintType::Summary, 1));
  return 0;
}
