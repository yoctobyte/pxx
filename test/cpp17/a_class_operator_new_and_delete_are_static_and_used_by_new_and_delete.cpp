// A class's operator new and operator delete are static members even when
// not declared static ([class.free]), and a new-expression of one object
// allocates with the class's own operator new. pxx called the delete with
// `this` (the pointer argument was garbage) and allocated with the global
// operator new: llvm's TrieRawHashMap corrupted the heap.
#include <cstdio>
#include <new>
static int news, dels, bad;
struct B {
  bool b = false;
  static void *operator new(size_t n) { ++news; return ::operator new(n); }
  void operator delete(void *p) { ++dels; if (!p) ++bad; ::operator delete(p); }
};
struct E {};
struct D final : public B, private E { int x = 1; };
struct P {
  int v = 7;
  void *operator new(size_t n) { ++news; return ::operator new(n); }
  void operator delete(void *p) { ++dels; ::operator delete(p); }
};
int main() {
  B *b = new B; delete b;
  D *d = new D; delete d;
  D *r = ::new (::operator new(sizeof(D))) D; delete r;
  P *p = new P; int v = p->v; delete p;
  P *a = new P[3]; delete[] a;
  std::printf("%d %d %d %d\n", news, dels, bad, v);
}
