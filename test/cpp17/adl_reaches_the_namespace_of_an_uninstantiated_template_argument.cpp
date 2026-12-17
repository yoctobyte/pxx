// swap (a, b) on N::d::it<std::string>: the associated namespaces include
// those of the template arguments, std through std::string. The argument
// was kept as the template-id basic_string<char>, not instantiated, so it
// brought no namespace and swap was "not declared" (nlohmann/json
// unit-concepts: swap (it1, it2) on two json iterators).
#include <cstdio>
#include <map>
#include <string>
#include <utility>
namespace N {
template <template <typename U, typename V, typename... Args> class O = std::map, class S = std::string> struct bj { S s; };
namespace d { template <class B> struct it { int v; }; }
}
int main() {
  N::d::it<std::string> a{1}, b{2};
  swap(a, b);
  N::d::it<N::bj<>> c{3}, e{4};
  swap(c, e);
  std::printf("%d %d %d %d\n", a.v, b.v, c.v, e.v);
}
