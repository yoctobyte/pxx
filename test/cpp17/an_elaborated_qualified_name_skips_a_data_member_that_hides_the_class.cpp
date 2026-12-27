#include <cstdio>
#include <memory>
// a data member named like its own type (clang APINotesReader:
// std::unique_ptr<Implementation> Implementation; initialized as
// `: Implementation (new class Implementation)`; DeclCXX.h's
// `struct DefinitionData *DefinitionData;` named as `struct
// CXXRecordDecl::DefinitionData &` in ASTImporter)
class R {
public:
  class Implementation { public: int v = 7; };
  R();
  int get() const { return Implementation->v; }
  struct DefinitionData { int a = 3; };
  struct DefinitionData *DefinitionData = nullptr;
private:
  std::unique_ptr<class Implementation> Implementation;
};
R::R() : Implementation(new class Implementation) {}
int main() {
  R r;
  struct R::DefinitionData d;
  struct R::DefinitionData &rd = d;
  r.DefinitionData = &rd;
  std::printf("%d %d\n", r.get(), r.DefinitionData->a);
}
