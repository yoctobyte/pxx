// Two lookups llvm-tblgen hit:
// - the range of a range-for is looked up outside the loop variable's
//   scope: `for (const Record *Records : Records.getAllDerivedDefinitions
//   (...))` (DXILEmitter.cpp) names the parameter;
// - a template parameter of a member template defined out of its class
//   hides a namespace member of that name: MCSchedule.h's
//   `template <typename MCSubtargetInfo, ...> int MCSchedModel::
//   computeInstrLatency (const MCSubtargetInfo &STI, ...)`.
#include <cstdio>
#include <vector>
struct K { std::vector<const int *> all() const { static int a = 3, b = 4; return {&a, &b}; } };
static int f(const K &Records) {
  int s = 0;
  for (const int *Records : Records.all()) s += *Records;
  return s;
}
namespace ns {
class Info;
struct Model {
  int k = 1;
  template <typename Info> int lat(const Info &I) const;
};
template <typename Info> int Model::lat(const Info &I) const { return I.cpu() + k; }
}
struct R { int cpu() const { return 41; } };
int main() { K k; ns::Model m; std::printf("%d %d\n", f(k), m.lat(R())); }
