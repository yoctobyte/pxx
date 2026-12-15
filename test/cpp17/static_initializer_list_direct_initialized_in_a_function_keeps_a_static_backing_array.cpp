#include <cstdio>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
static int live = 0;
struct E { int v; E(int x) : v(x) { ++live; } E(const E &o) : v(o.v) { ++live; } ~E() { --live; } };
static std::initializer_list<int> const gk{4, 5, 6};
static std::initializer_list<std::string_view> gs{"ab", "cde"};
static int smash(int salt) { volatile char pad[1024]; for (int i = 0; i < 1024; i++) pad[i] = (char)salt; return pad[7] - salt; }
static int f(int salt) {
  static std::initializer_list<std::pair<std::string_view, std::string_view>> const keys{
    {"Qt6Core_VERSION_MAJOR", "Qt6Core_VERSION_MINOR"}, {"Qt5Core_VERSION_MAJOR", "Qt5Core_VERSION_MINOR"}};
  static const std::initializer_list<int> eq = {1, 2, 3};
  static std::initializer_list<E> const objs{E(10), E(20)};
  int n = smash(salt);
  for (auto const &k : keys) n += (int)k.first.size() + (int)k.second.size();
  for (int x : eq) n += x;
  for (auto const &o : objs) n += o.v;
  return n;
}
struct H { std::vector<std::string> v; H() : v{"x", "yy"} {} };
int main() {
  int a = f(1), b = (smash(77), f(77)), c = (smash(99), f(99));
  int g = smash(5);
  for (int x : gk) g += x;
  for (auto s : gs) g += (int)s.size();
  H h1, h2;
  std::printf("%d %d %d %d %zu %zu live %d\n", a, b, c, g, h1.v[1].size(), h2.v.size(), live);
  return 0;
}
