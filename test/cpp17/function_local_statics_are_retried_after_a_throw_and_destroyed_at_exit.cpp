#include <cstdio>
#include <string>
#include <stdexcept>
struct D { const char *n; ~D() { std::printf("~D %s\n", n); } };
struct Z { ~Z() { std::puts("~Z"); } };
struct C { int k; C(int x) : k(x) { std::printf("C%d\n", k); } C() : C(7) {} ~C() { std::printf("~C%d\n", k); } };
static int tries = 0;
struct F { F() { if (++tries < 3) throw std::runtime_error("no"); } ~F() { std::puts("~F"); } int v = 5; };
static int f() { static F x; return x.v; }
static int g() { static F a[2]; return a[1].v; }
static int cnt(int x) { static int calls = 0; static const int first = x; static std::string s = "s" + std::to_string(x); return ++calls * 100 + first + (int)s.size(); }
static void once() { static D d{"agg"}; static Z z; static D two[2] = { {"one"}, {"two"} }; static C c[2] = { 1, 2 }; static C e[2][2]; auto l = [] { static C in(9); return in.k; }; std::printf("%d %d %s\n", l(), l(), two[1].n); }
template <class T> static T &inst() { static T t; return t; }
int main() {
  for (int i = 0; i < 4; i++) try { std::printf("%d\n", f()); } catch (const std::exception &e) { std::printf("%s %d\n", e.what(), tries); }
  tries = 1; for (int i = 0; i < 3; i++) try { std::printf("%d\n", g()); } catch (const std::exception &e) { std::printf("%s %d\n", e.what(), tries); }
  std::printf("%d %d\n", cnt(5), cnt(6)); once(); once(); inst<C>().k = 3; inst<C>(); std::puts("end");
}
