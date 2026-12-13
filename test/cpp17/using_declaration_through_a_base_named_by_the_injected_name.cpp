// `using AllocatorBase<BumpPtrAllocatorImpl>::Allocate;` inside the class
// template BumpPtrAllocatorImpl<...>: the injected class name is the
// current instantiation, a dependent type. pxx counted the argument-less
// name as non-dependent and instantiated AllocatorBase with it at parse
// time, so the using-declared member template Allocate<T> was the wrong
// instance's and `Alloc.Allocate<char> (n)` had no viable function (llvm
// StringSaver.cpp:16, FoldingSet.cpp:133, Allocator.h:440).
#include <cstdio>
#include <cstdlib>
#include <cstddef>
struct Align { size_t v; explicit Align(size_t a) : v(a) {} };
template <typename D> class Base {
public:
  void *Allocate(size_t Size, size_t A) { return static_cast<D *>(this)->Allocate(Size, A); }
  template <typename T> T *Allocate(size_t Num = 1) { return static_cast<T *>(Allocate(Num * sizeof(T), alignof(T))); }
  template <typename T> void Deallocate(T *p, size_t Num = 1) { static_cast<D *>(this)->Deallocate((const void *)p, Num * sizeof(T)); }
};
template <typename AllocT = int, size_t SlabSize = 4096>
class BumpImpl : public Base<BumpImpl<AllocT, SlabSize>> {
public:
  void *Allocate(size_t Size, Align A) { n += Size; return std::malloc(Size); }
  void *Allocate(size_t Size, size_t A) { return Allocate(Size, Align(A)); }
  using Base<BumpImpl>::Allocate;
  void Deallocate(const void *p, size_t Size) { freed += Size; std::free(const_cast<void *>(p)); }
  using Base<BumpImpl>::Deallocate;
  size_t n = 0, freed = 0;
};
typedef BumpImpl<> Bump;
struct Saver { Bump &Alloc; char *save(size_t k) { return Alloc.Allocate<char>(k + 1); } };
int main() {
  Bump b; Saver s{b};
  char *p = s.save(9); int *q = b.Allocate<int>();
  p[0] = 'x'; *q = 1;
  b.Deallocate(q);
  std::printf("%zu %zu\n", b.n, b.freed);
  std::free(p);
  return 0;
}
