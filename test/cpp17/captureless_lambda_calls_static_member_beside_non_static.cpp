// a captureless lambda calls a member overload set whose viable candidate
// is static (a static template beside non-static ones): sema built
// this->... before overload resolution, "`this` is not captured by this
// lambda" (cmake cmGeneratorExpressionNode.cxx's cmList::append (list, b, e))
#include <cstdio>
#include <string>
struct L {
  int n = 0;
  template <class It> int add(It a, It b, int extra = 0) { return n + (int)(b - a) + extra; }
  template <class It> static int add(std::string &s, It a, It b) { return (int)s.size() + (int)(b - a); }
  static int run() {
    std::string s = "ab"; const char *p = "wxyz";
    auto f = [](std::string &t, const char *q) { return L::add(t, q, q + 3); };
    return f(s, p);
  }
  int mem() { const char *p = "wxyz"; auto g = [this](const char *q) { return add(q, q + 2); }; return g(p); }
};
int main() { L l; l.n = 10; std::printf("%d %d\n", L::run(), l.mem()); return 0; }
