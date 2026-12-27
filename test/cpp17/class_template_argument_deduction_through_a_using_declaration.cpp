#include <cstdio>
#include <cstddef>
// class template argument deduction through a using-declaration, in a
// const member function (clang APINotesManager.h, llvm::ArrayRef named
// as clang's `using llvm::ArrayRef;`: return ArrayRef
// (CurrentModuleReaders).slice (0, HasPrivate ? 2 : 1);)
namespace l {
template <class T> struct AR {
  const T *p; std::size_t n;
  template <std::size_t N> AR(const T (&a)[N]) : p(a), n(N) {}
  AR(const T *q, std::size_t k) : p(q), n(k) {}
  AR slice(std::size_t b, std::size_t k) const { return AR(p + b, k); }
};
template <class T, std::size_t N> AR(const T (&)[N]) -> AR<T>;
}
namespace c {
using l::AR;
struct M {
  int *R[2] = {nullptr, nullptr};
  AR<int *> get(bool two) const { return AR(R).slice(0, two ? 2 : 1); }
};
}
int main() {
  c::M m;
  auto a = m.get(true), b = m.get(false);
  std::printf("%zu %zu %d\n", a.n, b.n, a.p[1] == nullptr);
}
