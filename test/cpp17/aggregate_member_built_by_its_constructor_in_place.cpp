// An aggregate's class member initialized through a constructor (or a call
// returning the class) is built at the member's address. pxx built it in a
// temporary and copied the bytes, so a pointer into the object (std::string's
// short-string buffer) pointed at the dead temporary: `struct P {
// std::string key_; }; P p{"ab"};` aborted in free() (jsoncpp's
// PathArgument shape).
#include <cstdio>
#include <string>
struct S {
  const char* p; char buf[8];
  S(const char* s) { p = buf; buf[0] = s[0]; buf[1] = 0; printf("ctor %c %d\n", s[0], (int)(p == buf)); }
  S(const S& o) { p = buf; buf[0] = o.buf[0]; buf[1] = 0; printf("copy\n"); }
  ~S() { printf("dtor %c %d\n", buf[0], (int)(p == buf)); }
};
struct N {
  const char* p; char buf[8];
  N(const char* s) { p = buf; buf[0] = s[0]; buf[1] = 0; }
};
struct PN { N k; int z; };
static S make(const char* s) { return S(s); }
struct P { S k; };
struct Q { int a; S k; int b; };
struct O { P p; int z; Q q; };
struct T { std::string key_; int n; };
static PN g{"g", 9};  // a global: built in place in the init function
int main() {
  P p{"a"};        printf("p %d\n", (int)(p.k.p == p.k.buf));
  Q q{1, "b", 2};  printf("q %d %d %d\n", q.a, (int)(q.k.p == q.k.buf), q.b);
  P r = {"c"};     printf("r %d\n", (int)(r.k.p == r.k.buf));
  P m{make("d")};  printf("m %d\n", (int)(m.k.p == m.k.buf));
  O o{{"e"}, 7, {3, "f", 4}};
  printf("o %d %d %d %d\n", (int)(o.p.k.p == o.p.k.buf), o.z, (int)(o.q.k.p == o.q.k.buf), o.q.b);
  printf("g %d %d\n", (int)(g.k.p == g.k.buf), g.z);
  T t{"hello", 5}; T u{std::string(40, 'x'), 6};
  printf("%s %d %zu %d\n", t.key_.c_str(), t.n, u.key_.size(), u.n);
  return 0;
}
