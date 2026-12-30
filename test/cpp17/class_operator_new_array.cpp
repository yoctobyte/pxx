// A class's own operator new[] and operator delete[] allocate and free its
// arrays ([expr.new]/12, [expr.delete]/10). A sized usual operator delete[]
// (void *, size_t) makes an array cookie even for a trivial element type,
// and is given the whole allocation's size. pxx called _Znam / _ZdaPv.
#include <cstdio>
#include <cstdlib>

struct A {            // trivial, unsized delete[]: no cookie
  int a = 1;
  void *operator new[](std::size_t n) { std::printf("A new[] %zu\n", n); return std::malloc(n); }
  void operator delete[](void *p) { std::printf("A delete[]\n"); std::free(p); }
};
struct T {            // trivial, sized delete[]: a cookie
  int a;
  void *operator new[](std::size_t n) { std::printf("T new[] %zu\n", n); return std::malloc(n); }
  void operator delete[](void *p, std::size_t n) { std::printf("T delete[] %zu\n", n); std::free(p); }
};
struct D {            // a destructor: a cookie
  int a = 1;
  ~D() { std::printf("~D %d\n", a); }
  void *operator new[](std::size_t n) { std::printf("D new[] %zu\n", n); return std::malloc(n); }
  void operator delete[](void *p, std::size_t n) { std::printf("D delete[] %zu\n", n); std::free(p); }
};
struct E : D { long e = 0; };   // inherits D's

int main() {
  A *a = new A[3]; std::printf("%d\n", a[2].a); delete[] a;
  unsigned n = 5;
  T *t = new T[n]; t[4].a = 7; std::printf("%d\n", t[4].a); delete[] t;
  D *d = new D[2]; d[0].a = 4; d[1].a = 5; delete[] d;
  E *e = new E[2]; delete[] e;
  A *z = nullptr; delete[] z;
  int *plain = new int[4](); std::printf("%d\n", plain[3]); delete[] plain;
  return 0;
}
