// Structured bindings to a class's data members: an aggregate, std::pair
// (also through references, as map::emplace's `auto&& [__a, __v] =
// pair<_Args&...>(__args...)` in a template body), a const binding, and a
// class whose members are in its base. Only the `[a,b]` parse existed, so
// the names were never declared (gcc cc1plus, std::map::emplace).
// g++ prints "3 4 7 5 6 / 9 / 1 2 / 8 / 3".
#include <cstdio>
#include <map>
#include <string>
#include <utility>
struct P { int x; long y; };
struct B { int u, v; };
struct D : B { };
template <typename... A>
int first_plus (A &... args)
{
  auto &&[a, b] = std::pair<A &...> (args...);
  a += 1;
  return a + b;
}
P global_p { 1, 2 };
auto [gx, gy] = global_p;
int main ()
{
  P p { 3, 4 };
  auto [a, b] = p;
  auto &[c, d] = p;
  c = 7;
  std::pair<int, int> q (5, 6);
  auto [e, f] = q;
  std::printf ("%d %ld %d %d %d\n", a, b, p.x, e, f);
  int i = 3, j = 5;
  std::printf ("%d\n", first_plus (i, j) + (i - 4));
  D dd;
  dd.u = 1;
  dd.v = 2;
  const auto [g, h] = dd;
  std::printf ("%d %d\n", g, h);
  std::printf ("%d\n", (int) (gx + gy + 5));
  std::map<std::string, int> m;
  std::string k ("a");
  int v = 3;
  m.emplace (k, v);
  std::printf ("%d\n", m["a"]);
  return 0;
}
