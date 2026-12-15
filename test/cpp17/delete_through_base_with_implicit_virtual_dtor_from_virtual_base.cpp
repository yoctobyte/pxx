#include <cstdio>
#include <memory>
#include <string>
#include <vector>
struct V { virtual ~V(); std::string vs = "v"; };
V::~V() {}
struct A : virtual V { std::string as = "a"; };
struct B : virtual V { std::string bs = "b"; };
struct C : public A, public B { C() {} std::string cs = "c"; };
int main() {
  std::vector<std::unique_ptr<B>> v;
  v.emplace_back(new C);
  v.clear();
  B *pb = new C;
  delete pb;
  std::printf("ok\n");
  return 0;
}
