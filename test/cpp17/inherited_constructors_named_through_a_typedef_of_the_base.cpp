// using TS::TS; and using std::string::string;: the qualifier is a typedef
// of the base, at namespace scope. Sema looked for that typedef only in
// the class's and the base's scopes, so nothing was inherited (nlohmann
// unit-bson's huge_string_t : std::string).
#include <cstdio>
struct A { A() {} };
struct B { int v; B() : v(0) {} B(const char *p, unsigned long n, const A &a = A()) : v((int)n + (p ? 100 : 0)) { (void)a; } B(unsigned long n, char c) : v((int)n * c) {} };
struct D : B { using B::B; D() = default; D(const B &b) : B(b) {} };
template <class T> struct TB { int v; TB() : v(0) {} TB(const char *p, unsigned long n, const A &a = A()) : v((int)n + (p ? 200 : 0)) { (void)a; } };
typedef TB<char> TS;
namespace ns { typedef TB<char> ts; }
struct E : TS { using TS::TS; E() = default; };
struct F : ns::ts { using ns::ts::ts; F() = default; };
#include <string>
struct hs : std::string { using std::string::string; hs() = default; };
int main() {
  char cb[4] = "xy"; hs h(cb, 1); std::printf("%s\n", h.c_str());
  char buf[4] = "ab";
  D d(buf, 2);
  E e(buf, 3);
  F f(buf, 4);
  std::printf("%d %d %d\n", d.v, e.v, f.v);
}
