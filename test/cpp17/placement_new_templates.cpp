// new (ptr) T constructs at ptr (operator new(size_t, void*)), inside class
// template members too (gcc alloc-pool.h `::new (m_allocator.allocate ()) T`)
// and for scalars; equal to g++
#include <new>
#include <stdio.h>
struct L { int v = 4; L() { } L(int x) : v(x) { } };
static char buf[64];
template <typename T> struct oa {
  T *alloc() { return ::new (buf) T; }
  T *alloc(int x) { return new (static_cast<void *>(buf + 16)) T(x); }
};
int main() {
  oa<L> o;
  L *b = o.alloc();
  L *c = o.alloc(9);
  int *i = new (buf + 32) int(5);
  printf("%d %d %d %d %d %d\n", b->v, c->v, *i, (int)((char *)b - buf), (int)((char *)c - buf), (int)((char *)i - buf));
  return 0;
}
