// ::new and ::delete use the global allocation functions, never the class's
// own ([expr.new]/12, [expr.delete]/9); a virtual destructor under ::delete
// frees the most derived object. A program's replacement ::operator new /
// delete is the one strong definition, and the default array and sized
// forms call it ([new.delete.array]). pxx used the class's for ::new /
// ::delete, made the replacement weak and never called it for new[].
#include <cstdio>
#include <cstdlib>
#include <new>
static int gnew, gdel;
void *operator new(std::size_t n) { ++gnew; void *p = std::malloc(n); if (!p) throw std::bad_alloc(); return p; }
void operator delete(void *p) noexcept { ++gdel; std::free(p); }
void operator delete(void *p, std::size_t) noexcept { ++gdel; std::free(p); }
struct N { int a = 1; static void *operator new(std::size_t n) { std::printf("N new\n"); return std::malloc(n); } static void operator delete(void *p) { std::printf("N del\n"); std::free(p); }
  static void *operator new[](std::size_t n) { std::printf("N new[]\n"); return std::malloc(n); } static void operator delete[](void *p) { std::printf("N del[]\n"); std::free(p); } };
struct V { int v = 2; virtual ~V() { std::printf("~V\n"); } static void operator delete(void *p) { std::printf("V del\n"); std::free(p); } };
struct X { long pad = 0; virtual ~X() {} };
struct W : X, V { long w = 3; ~W() override { std::printf("~W\n"); } };
struct D { int d = 4; ~D() { std::printf("~D\n"); } static void operator delete[](void *p) { std::printf("D del[]\n"); std::free(p); } };
template <class T> void killg(T *p) { ::delete p; }
int main() {
  N *a = ::new N; ::delete a;
  N *b = new N; delete b;
  N *c = ::new N[2]; ::delete[] c;
  V *v = new W; ::delete v;
  V *v2 = new W; delete v2;
  D *d = ::new D[2]; ::delete[] d;
  N *t = ::new N; killg(t);
  std::printf("gnew=%d gdel=%d\n", gnew, gdel);
  return 0;
}
