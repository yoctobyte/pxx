#include <cstdio>
#include <string>
namespace {
int which() { return 2; }
struct Tag { std::string s; Tag() : s("bb") {} };
Tag tag;
int counter = 20;
}
int a_value();
int main()
{
  std::printf("%d %d\n", a_value(), which() * 100 + counter + (int)tag.s.size() + (tag.s == "bb" ? 1000 : 0));
  return 0;
}
