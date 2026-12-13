// C++11 raw string literals: R"(...)" and R"d(...)d" keep quotes,
// backslashes, comment openers and macro names as written, span lines, and
// leave __LINE__ after them right (cmake's regexes and XML snippets)
#include <cstdio>
#include <cstring>
#define FOO 42
int main() {
  const char* a = R"(<?xml version="1.0"?>)";
  const char* b = R"x(a)" // FOO /* c */ \n
line2)x";
  const char* c = R"(tab	"q" \ end)";
  const char* d = u8R"(u8)" "+" R"(cat)";
  int ln = __LINE__;
  std::printf("[%s] [%s] [%s] [%s] %d %d\n", a, b, c, d, (int)std::strlen(b), ln);
  const char* e = R"(^([0-9]+(\.[0-9]+)?)$)";
  std::printf("%s %d\n", e, FOO);
  return 0;
}
