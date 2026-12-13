// a name before `::` finds only namespaces, types and templates
// ([basic.lookup.qual]/1): inside `template <int Align, ...>`,
// `Align::Of<T> ()` is the class llvm::Align, not the parameter (llvm
// TrailingObjects.h:153, "`Align` is not a namespace or class")
#include <cstdio>
namespace llvm {
struct Align {
  unsigned long v;
  template <typename T> static constexpr Align Of() { return Align{alignof(T)}; }
  static constexpr unsigned long One = 1;
};
template <int Align, typename T> struct Impl {
  static unsigned long get() { return Align::Of<T>().v + Align + Align::One; }
};
template <unsigned long Align> constexpr unsigned long twice() { return Align * 2 + Align::One; }
}
int main() {
  std::printf("%lu %lu\n", llvm::Impl<100, double>::get(), llvm::twice<20>());
  return 0;
}
