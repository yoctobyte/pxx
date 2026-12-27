#include <cstdio>
#include <memory>
// a class declared, then a data member of its name, then the class defined
// out of line and its members too (clang APINotesReader.h: class
// Implementation; std::unique_ptr<Implementation> Implementation; then
// class APINotesReader::Implementation { ... } and
// APINotesReader::Implementation::getIdentifier)
class R {
  class Implementation;
  std::unique_ptr<Implementation> Implementation;
public:
  R();
  ~R();
  int get() const;
};
class R::Implementation {
public:
  int v = 7;
  int twice() const;
};
int R::Implementation::twice() const { return v * 2; }
R::R() : Implementation(new class Implementation) {}
R::~R() = default;
int R::get() const { return Implementation->twice(); }
int main() { R r; std::printf("%d\n", r.get()); }
