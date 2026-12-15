#include <cstdio>
#include <string>
namespace ns { struct P { int a; int b; }; struct Q { std::string s; int b; }; }
struct G { int a; int b; };
int main() {
  ns::P p1 = ::ns::P{1, 2};
  G g1 = ::G{3, 4};
  ns::Q q1 = ::ns::Q{"q", 5};
  auto p2 = ::ns::P{6, 7};
  std::printf("%d %d %d %d %s %d %d %d\n", p1.a, p1.b, g1.a, g1.b, q1.s.c_str(), q1.b, p2.a, p2.b);
  return 0;
}
