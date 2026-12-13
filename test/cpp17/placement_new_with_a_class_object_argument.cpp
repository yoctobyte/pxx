// `new (Alloc (8)) T (...)`: a parenthesis that starts with a type but is
// followed by a type is a placement whose argument is a class object
// (llvm MemoryBuffer.cpp, `new (NamedBufferAlloc (BufferName))
// MemoryBufferMem<MemoryBuffer> (...)`); it was taken for `new (type-id)`
// ("expected a parameter type"). `new (int) (5)` stays the type-id form.
#include <cstdio>
#include <cstdlib>
#include <new>
namespace { struct Alloc { int n; Alloc(int n) : n(n) {} }; }
static int seen = 0;
void *operator new(size_t N, const Alloc &a) { seen += a.n; return std::malloc(N + a.n); }
struct MB { int v = 0; virtual ~MB() {} };
namespace { template <typename B> class Mem : public B { public: Mem(int x, bool) { this->v = x; } }; }
MB *make(int x) {
  auto *r = new (Alloc(8))
      Mem<MB>(x, true);
  return r;
}
int main() {
  MB *m = make(42);
  int *p = new (int)(5);
  alignas(int) char buf[sizeof(int)];
  int *q = new (buf) int(7);
  std::printf("%d %d %d %d\n", m->v, seen, *p, *q);
  delete p;
  return 0;
}
