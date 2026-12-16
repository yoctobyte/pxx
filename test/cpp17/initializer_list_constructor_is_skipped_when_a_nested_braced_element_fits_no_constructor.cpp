#include <cstdio>
#include <vector>
#include <string>
#include <map>
#include <array>
struct R { const char *p; R(const char *s) : p(s) {} R(const char *s, int) : p(s) {} };
struct Agg { int a; double b; };
int main() {
  std::vector<R> e{{"A", "B", "C", "D"}};
  std::vector<R> f{{"A", 1}};
  std::vector<R> one{{"Q"}};
  std::vector<std::pair<int, int>> vp{{1, 2}, {3, 4}};
  std::map<int, std::string> m{{1, "a"}, {2, "bb"}};
  std::vector<std::vector<int>> vv{{1, 2}, {3}};
  std::vector<std::string> vs{{"ab"}, {"cde"}};
  std::vector<Agg> va{{1, 2.5}, {3, 4.5}};
  std::vector<std::array<int, 2>> vr{{1, 2}, {3, 4}};
  std::printf("%zu %s%s %zu %s %zu %s\n", e.size(), e[0].p, e[3].p, f.size(), f[0].p, one.size(), one[0].p);
  std::printf("%zu %d %zu %s %zu %zu %zu %s %zu %.1f %zu %d\n", vp.size(), vp[1].first, m.size(), m[2].c_str(), vv.size(), vv[0].size(),
              vs.size(), vs[1].c_str(), va.size(), va[1].b, vr.size(), vr[1][1]);
}
