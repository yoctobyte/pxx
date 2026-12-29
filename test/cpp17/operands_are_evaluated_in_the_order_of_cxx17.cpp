// C++17 fixes the evaluation order of <<, [], ., (), = and braced lists
// (not here: `a[i] = f()` where f changes i, which g++ 15 still does left to right; clang and pxx follow the standard)
#include <cstdio>
#include <iostream>
#include <map>
#include <string>
#include <vector>
static int n = 0; static int nx() { return ++n; }
struct T { std::string s; T &operator<<(int x) { s += std::to_string(x); return *this; } T &operator<<(const std::string &x) { s += x; return *this; } };
struct F { std::string s; }; F &operator<<(F &f, int x) { f.s += std::to_string(x); return f; } F &operator>>(F &f, int x) { f.s += "r" + std::to_string(x); return f; }
struct V { int a[9]{}; int &operator[](int i) { std::printf("[%d]", i); return a[i]; } V &operator=(int x) { a[0] = x; return *this; } V &operator+=(int x) { a[0] += x; return *this; } V *operator->() { return this; } int operator()(int x) { return x; } int operator,(int x) { return x; } };
struct A { int v; A &operator=(const A &o) { v = o.v; return *this; } A &operator+=(const A &o) { v += o.v; return *this; } };
static V gv; static V &tr(const char *s) { std::printf("%s ", s); return gv; } static int ti(const char *s, int i) { std::printf("%s ", s); return i; } static A ga[3]; static A &ta(const char *s, int i) { std::printf("%s ", s); return ga[i]; }
struct Ch { std::string s; Ch &add(int x) { s += std::to_string(x); return *this; } };
struct St { St(int a, int b, int c) { std::printf("%d%d%d\n", a, b, c); } };
static int gi = 0; static int garr[5]; static int bump() { ++gi; return 7; }
struct O { int id; int f(int x) { return id * 10 + x; } }; static O oa{1}, ob{2}; static O *gp = &oa; static int swo() { gp = &ob; return 3; }
struct H { O *p = &oa; int sw() { p = &ob; return 4; } int go() { return p->f(sw()); } int arr[4]{}; int i = 0; int nxt() { return ++i; } void set() { arr[i] = nxt(); } };
static void builtin_operators() { printf("%d\n", gp->f(swo())); H h; printf("%d\n", h.go()); int i = 0, a[4] = {0}; a[i] = i++ + 5; printf("%d%d\n", a[0], a[1]); i = 0; a[i++] = i; printf("%d\n", a[0]); int j = 1; j += j++ * 2; printf("%d\n", j); O oo[2] = {{1}, {2}}, *q = oo; printf("%d\n", q->f((q++)->id)); int s = (gi = 1) << (gi = 2); printf("%d\n", s); }
struct Sb { St b; St m; Sb() : b{nx(), nx(), nx()}, m{nx(), nx(), nx()} {} };
struct Sd : St { Sd() : St{nx(), nx(), nx()} {} };
struct Sf { St f{nx(), nx(), nx()}; };
static void braced() {
  n = 0; St{nx(), nx(), nx()}; n = 0; delete new St{nx(), nx(), nx()}; n = 0; St e = {nx(), nx(), nx()};
  n = 0; Sb b; n = 0; Sd d; n = 0; Sf f; n = 0; int k = 1; St g{k, ++k, k}; int *p = new int[3]{k++, k++, k}; std::printf("%d%d%d\n", p[0], p[1], p[2]); delete[] p;
}
int main() {
  braced();
  builtin_operators();
  n = 0; T t; t << nx() << nx() << nx(); std::puts(t.s.c_str()); n = 0; F f; f << nx() << nx() >> nx(); std::puts(f.s.c_str()); n = 0; std::cout << nx() << ' ' << nx() << ' ' << std::to_string(nx()) << std::endl;
  tr("L")[ti("i", 2)]; std::puts(""); tr("L") = ti("R", 1); std::puts(""); tr("L") += ti("R", 1); std::puts(""); ta("L", 0) = ta("R", 1); std::puts(""); ta("L", 0) += ta("R", 1); std::puts(""); tr("f")(ti("a", 3)); std::puts(""); (tr("L"), ti("R", 4)); std::puts("");
  int a[3] = {0}; a[ti("li", 0)] = ti("ri", 5); std::puts(""); n = 0; Ch c; c.add(nx()).add(nx()).add(nx()); std::puts(c.s.c_str()); n = 0; St s{nx(), nx(), nx()}; n = 0; std::vector<int> v{nx(), nx(), nx()}; std::printf("%d%d%d\n", v[0], v[1], v[2]);
  std::map<int, int> m; m[7] = (int)m.size(); std::printf("%d\n", m[7]); std::string e = "but I have heard it works even if you don't believe in it"; e.replace(0, 4, "").replace(e.find("even"), 4, "only").replace(e.find(" don't"), 6, ""); std::puts(e.c_str()); int k = 0; T t2; t2 << k++ << k++ << k; std::puts(t2.s.c_str());
}
