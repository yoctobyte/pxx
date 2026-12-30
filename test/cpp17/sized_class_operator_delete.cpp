// A class whose only operator delete is the sized one, (void *, size_t), is
// freed through it, with the object's size: it is the usual deallocation
// function then. pxx called the global ::operator delete instead, so memory
// a class-specific operator new took from a pool went to free(): gcc's
// _slp_tree (slp_tree_pool) and `free(): invalid pointer` in a pxx-built cc1.
#include <cstdio>
#include <cstdlib>

static char pool[1024];
static unsigned used, given_back;

struct Pooled {
  int a;
  Pooled() : a(1) {}
  ~Pooled() {}
  void *operator new(std::size_t n) { void *p = pool + used; used += (n + 15) & ~15u; return p; }
  void operator delete(void *, std::size_t n) { given_back += (unsigned)n; }
};

struct Base {
  int a = 1;
  virtual ~Base() {}
  void *operator new(std::size_t n) { std::printf("new %zu\n", n); return std::malloc(n); }
  void operator delete(void *p, std::size_t n) { std::printf("delete %zu\n", n); std::free(p); }
};
struct Derived : Base { long b[3] = {}; ~Derived() override {} };

int main() {
  Pooled *p = new Pooled;
  delete p;
  Pooled *q = new Pooled;
  delete q;
  std::printf("pool used=%u given back=%u\n", used, given_back);
  Base *b = new Base;
  delete b;
  Base *d = new Derived;
  delete d;   // through the virtual destructor: Derived's size
  return 0;
}
