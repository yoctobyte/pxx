// a block-scope static of class type (or an array of them) is constructed
// once, when control first passes it, and a captureless lambda's body names
// it too (cmake's static const cm::string_view prop_names[] read through
// std::begin in a lambda: undeclared in the lambda's C function; an array of
// class objects was also rebuilt on every call)
#include <algorithm>
#include <cstdio>
#include <iterator>
#include <string_view>
static int built = 0;
struct C { int v; C(int x) : v(x) { ++built; } };
static int run(int v) {
  static const std::string_view names[] = { "AB", "CDE", "F" };
  static C cs[] = { C(1), C(2), C(3) };
  static C one(40);
  auto has = [](int n) {
    return std::any_of(std::begin(names), std::end(names), [&n](std::string_view s) { return (int)s.size() == n; });
  };
  auto sum = []() { int t = one.v; for (const C& c : cs) t += c.v; return t; };
  cs[0].v += 1;
  return has(v) * 1000 + sum();
}
static int local_kind(int k) {
  struct L { int a; L(int x) : a(x * 2) { ++built; } };
  static L ls[] = { L(1), L(5) };
  auto g = [](int i) { return ls[i].a; };
  return g(k);
}
int main() {
  int a = run(3), b = run(9), c = run(1);
  std::printf("%d %d %d built=%d\n", a, b, c, built);
  std::printf("%d %d built=%d\n", local_kind(0), local_kind(1), built);
  return 0;
}
