// A std::map whose value is a class holding std::map members: the node's
// __aligned_membuf<pair<const K, V>> is sized from the complete V, even
// when V was first laid out before its members' template-ids were
// resolved (cmake cmCPackIFWGenerator's std::map<std::string,
// cmCPackIFWPackage>). A too-small node overwrites its neighbours.
#include <cstdio>
#include <map>
#include <set>
#include <string>
class Gen;
struct Common { Gen *G = nullptr; virtual ~Common() = default; };
class Pkg : public Common {
public:
  struct DS { std::string Name; bool operator<(const DS &o) const { return Name < o.Name; } };
  std::map<std::string, std::string> DisplayName, Description;
  std::set<Pkg *> Deps;
  std::string Version = "1.0";
  int n = 0;
};
class Gen {
public:
  using PackagesMap = std::map<std::string, Pkg>;
  PackagesMap Packages;
};
int main() {
  Gen g;
  for (int i = 0; i < 50; ++i) {
    Pkg &p = g.Packages[std::string("pkg") + std::to_string(i)];
    p.n = i; p.DisplayName["en"] = "name" + std::to_string(i); p.Version = std::string(40, 'v');
  }
  long s = 0; std::size_t len = 0;
  for (auto &kv : g.Packages) { s += kv.second.n; len += kv.second.DisplayName["en"].size() + kv.second.Version.size(); }
  std::printf("%zu %ld %zu %d\n", g.Packages.size(), s, len, (int)(sizeof(std::pair<const std::string, Pkg>) > sizeof(Pkg)));
}
