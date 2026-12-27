#include <cstdio>
#include <initializer_list>
#include <utility>
#include <vector>
// direct-list-initialization picks an explicit initializer-list
// constructor with a defaulted further parameter, beside one over pairs
// (llvm Orc SymbolLookupSet SLS{RegisterImplName, UnregisterImplName})
struct Name { int id; };
enum class LF { Required = 1, Weak = 2 };
struct Set {
  using value_type = std::pair<Name, LF>;
  std::vector<value_type> S;
  Set() = default;
  Set(std::initializer_list<value_type> E) { for (auto &e : E) S.push_back(e); }
  explicit Set(Name n, LF f = LF::Required) { S.push_back({n, f}); }
  explicit Set(std::initializer_list<Name> Ns, LF f = LF::Required) { for (auto &n : Ns) S.push_back({n, f}); }
};
int main() {
  Name a{3}, b{4};
  Set s{a, b};
  Set t{{a, LF::Weak}};
  int sum = 0;
  for (auto &e : s.S) sum += e.first.id * (int)e.second;
  std::printf("%d %d %d\n", (int)s.S.size(), sum, (int)t.S[0].second);
}
