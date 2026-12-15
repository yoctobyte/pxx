#include <cstdio>
#include <string>
static int live = 0, made = 0;
struct Tmp { Tmp() { ++live; ++made; } ~Tmp() { --live; } };
struct S { int v; S(const char *, const Tmp & = Tmp()) : v(1) {} };
struct V { virtual ~V() {} virtual int dir() const = 0; int vv = 3; };
struct A : virtual V { int a = 5; };
struct B : virtual V { int dir() const override { return d.v + b; } int b = 7; S d = "bdir"; };
struct C : A, B { };
struct D : A, B { D() {} };
struct E : virtual V { E() {} int dir() const override { return s.size(); } std::string s = "eee"; };
struct F : A, E { };
int main() {
  { C c; V *v = &c; std::printf("C %d live %d made %d\n", v->dir(), live, made); }
  { D d; V *v = &d; std::printf("D %d live %d made %d\n", v->dir(), live, made); }
  { F f; V *v = &f; std::printf("F %d live %d made %d\n", v->dir(), live, made); }
  { B b; std::printf("B %d live %d made %d\n", b.dir(), live, made); }
  return 0;
}
