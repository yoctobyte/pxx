// see an_explicit_function_instantiation_is_exported_lib.cpp
#include <cstdio>
namespace ns {
struct S { static const int k = 3; };
template <class T> int twice(int n);
struct Node { int v; };
class OB { public: virtual ~OB() {} virtual int left(const Node &N); virtual int right(const Node &N); };
struct D : OB { int left(const Node &N) override { return 100 * N.v; } };
}
int use();
int main() {
  ns::OB *b = new ns::D; ns::Node n{4};
  std::printf("%d %d %d %d\n", ns::twice<ns::S>(5), use(), b->left(n), b->right(n));
  delete b;
}
