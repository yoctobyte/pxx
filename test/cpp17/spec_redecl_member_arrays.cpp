#include <stdio.h>
#include <string_view>
// an explicit specialization declared again after its definition (as
// <string_view> does through <iosfwd>) kept no members; an array member
// initialized from a braced list in a constructor was assigned as an array
template <class T> struct tr { static int f() { return 1; } };
template <> struct tr<char> { static int f() { return 2; } };
template <> struct tr<char>;
struct Big { int v[4]; int w[3] = {7, 8}; Big() : v{1, 2, 3, 4} {} Big(int) : v{9} {} };
// unary & of a class operand where only a binary operator& is in scope
// (<sstream>'s this->init(&_M_stringbuf) beside the ios flag operators)
namespace fl {
enum E { a = 1, b = 2 };
inline E operator&(E x, E y) { return E((int)x & (int)y); }
struct B { int k = 5; };
template <class T> struct S { B m; int got; void init(B *p) { got = p->k; } S() { this->init(&m); } };
}
int main() {
  fl::S<int> fs;
  fl::B fb;
  fl::B *fp = &fb;
  printf("%d %d %d\n", fs.got, fp->k, (int)(fl::a & fl::b));
  printf("%d %d %d\n", tr<char>::f(), tr<int>::f(), (int)std::char_traits<char>::length("abcd"));
  Big a; Big b(0);
  printf("%d %d %d %d %d %d %d\n", a.v[0], a.v[3], a.w[1], a.w[2], b.v[0], b.v[3], b.w[0]);
  std::string_view v = "abcdef";
  std::string_view w = v.substr(2, 3);
  printf("%zu %.*s\n", v.size(), (int)w.size(), w.data());
  return 0;
}
