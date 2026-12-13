// `for (auto x : { a, b })` and `auto l = { a, b }` deduce
// std::initializer_list<E> after an initializer_list<int> instance exists:
// lookup of the name in std answered with that instance, a class, so the
// list was no initializer_list and a range-for fell back to begin(range) by
// argument-dependent lookup, which a `using std::begin;` in the element's
// namespace made fail ("`begin` was not declared": cmake's
// for (auto name : { "/etc/os-release"_s, ... }) with cm's using std::begin)
// (<vector>, <bitset> and <limits> together make one before main)
#include <bitset>
#include <cstdio>
#include <limits>
#include <initializer_list>
#include <iterator>
#include <string_view>
#include <vector>
namespace cm {
using std::begin;
using std::end;
struct S { int v; };
struct sv : std::string_view { sv(const char* p, std::size_t n) : std::string_view(p, n) {} };
inline sv operator"" _s(const char* p, std::size_t n) { return sv(p, n); }
}
using cm::operator"" _s;
static std::vector<int> early = { 1, 2, 3 };   // an initializer_list<int> instance
static auto names = { "aa"_s, "bbb"_s };
int main() {
  int t = 0;
  for (auto x : { cm::S{1}, cm::S{20} }) t += x.v;
  for (auto n : { "a"_s, "bb"_s }) t += (int)n.size() * 100;
  for (auto const& n : names) t += (int)n.size() * 1000;
  auto l = { 4, 5 };
  for (int v : l) t += v * 10000;
  std::printf("%d %d\n", t, (int)early.size());
  return 0;
}
