// A destructor called through a pointer to const or on a const volatile
// object ([class.dtor]): llvm Use::zap's `(--Stop)->~Use ()` with
// `const Use *Stop` had "no viable function for a call to ~Use".
#include <cstdio>
#include <new>
int n;
struct U { int v; U(int x) : v(x) {} ~U() { n += v; } };
int main() {
  alignas(U) unsigned char buf[3 * sizeof(U)];
  U *s = reinterpret_cast<U *>(buf);
  for (int i = 0; i < 3; i++) new (s + i) U(i + 1);
  const U *e = s + 3;
  while (s != e) (--e)->~U();
  const volatile U cu(10); cu.~U();
  std::printf("%d\n", n);
  n = 0;
}
