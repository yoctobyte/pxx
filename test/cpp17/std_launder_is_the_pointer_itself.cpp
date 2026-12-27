#include <cstdio>
#include <new>
// std::launder (<new>, guarded by __has_builtin (__builtin_launder))
// (clang ExternalASTSource.h: return *std::launder (reinterpret_cast<U *> (Obj));)
struct X { int a; };
alignas(X) unsigned char buf[sizeof(X)];
int main() {
  new (buf) X{41};
  X *p = std::launder(reinterpret_cast<X *>(buf));
  p->a++;
  std::printf("%d %d\n", p->a, std::launder(p) == p);
}
