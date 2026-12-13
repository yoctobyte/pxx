// `for (auto [a, b] : range)`: the bound names take the element's member
// types (llvm FloatingPointMode.cpp, `for (auto [BitTest, Name] :
// NoFPClassName) if ((Mask & BitTest) == BitTest)`); the range-for
// rewrite dropped the binding declarations, so `BitTest` was an undeduced
// auto ("invalid operands to `&` (unsigned int, auto)")
#include <cstdio>
#include <map>
#include <string>
#include <utility>
enum E : unsigned { A = 1, B = 2, C = 4 };
static constexpr std::pair<E, const char *> Names[] = { {A, "a"}, {C, "c"} };
struct P { E e; const char *n; };
static P Names2[] = { {B, "b"}, {C, "c"} };
int main() {
  unsigned m = 5; int t = 0;
  for (auto [Bit, Name] : Names) if ((m & Bit) == Bit) t += Name[0];
  for (const auto &[Bit, Name] : Names2) t += (int)Bit;
  for (auto &[Bit, Name] : Names2) Bit = A;
  std::map<std::string, int> mp{{"x", 1}, {"yy", 2}};
  for (auto &[k, v] : mp) v += (int)k.size() * 10;
  int s = 0;
  for (const auto &[k, v] : mp) s += v;
  std::printf("%d %d %d\n", t, (int)Names2[1].e, s);
  return 0;
}
