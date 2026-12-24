// see an_inline_virtual_defined_out_of_class_exports_its_vtable_weak_lib.cpp
#include <cstdio>
namespace ns {
struct Node { int v; };
class OB { public: virtual ~OB() {} virtual void printLeft(const Node &N); int x = 0; };
}
int use();
int main() {
  ns::OB *b = new ns::OB; ns::Node n{4};
  b->printLeft(n); b->printLeft(n);
  std::printf("%d %d\n", use(), b->x);
  delete b;
}
