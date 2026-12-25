// [Itanium 1.1] a class with a default member initializer is not a POD
// for the purpose of layout (its default constructor is not trivial), so
// a derived class's members go into its tail padding, as g++ lays them
// out. llvm's SimpleAAQueryInfo over AAQueryInfo came out 8 bytes larger.
#include <cstdio>
#include <cstddef>
struct A { long l; int i = 0; };
struct B : A { int x; };
struct C { long l; int i; };
struct D : C { int x; };
template <class T> struct G { T l; int i = 1; };
struct H : G<long> { int x; };
int main() {
  B b; b.x = 5;
  H h; h.x = 6;
  std::printf("%zu %zu %zu %zu %d %d %d\n", sizeof(B), offsetof(B, x), sizeof(D), sizeof(H), b.i, h.i, b.x + h.x);
}
