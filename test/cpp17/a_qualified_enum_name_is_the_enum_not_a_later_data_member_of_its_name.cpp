#include <cstdio>
// a nested name followed by `::` names a type, not the data member that
// later reuses the name (llvm DWARFLinker CompileUnit::Stage)
struct CU {
  enum class Stage : unsigned char { Created = 0, Loaded, Cleaned = 7 };
  Stage getStage() const { return Stage; }
  void setStage(Stage Stage) { this->Stage = Stage; }
  Stage Stage = Stage::Created;
};
static int link(CU &u, enum CU::Stage until = CU::Stage::Cleaned) { u.setStage(until); return (int)u.getStage(); }
int main() { CU u; int a = (int)u.getStage(); std::printf("%d %d %d\n", a, link(u), link(u, CU::Stage::Loaded)); }
