// a namespace-scope `static auto v = { ... };` (a std::initializer_list)
// used in a member function declared before it and defined after it:
// sema analyses by declaration order, so the function body came first and
// saw v's bare `auto`; a range-for over it found no begin (cmake
// cmLocalGenerator.cxx's ruleReplaceVars, used in the constructor)
#include <cstdio>
#include <string>
struct G {
  int n = 0;
  G(int k);
  int count() const;
};
static auto vars = { "A_${LANG}", "B", "C_${LANG}" };
static auto nums = { 3, 4, 5 };
G::G(int k) : n(k) {
  for (std::string s : vars)
    if (s.find("${LANG}") != std::string::npos) n++;
}
int G::count() const {
  int c = 0;
  for (int x : nums) c += x;
  return c + (int)vars.size() + n;
}
int main() {
  G g(1);
  std::printf("%d %d %zu\n", g.n, g.count(), nums.size());
  return 0;
}
