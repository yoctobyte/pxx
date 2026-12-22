// A braced element deduces no template argument, so a constructor
// template's constraint `__valid_args<_UTypes...> ()` has an argument with
// no type: no specialization of the member template is made, and the
// tuple takes the element as its pair (nlohmann
// unit-brace-init-copy-semantics: tuple<pair<string, int>> {{"a", 1}}).
#include <cstdio>
#include <string>
#include <tuple>
#include <utility>
int main() {
  std::tuple<std::pair<std::string, int>> t{{"a", 1}};
  std::tuple<int> a{5};
  std::pair<int, int> p{1, 2};
  std::tuple<std::pair<int, int>> u{p};
  std::tuple<std::pair<int, int>> w(u);
  std::printf("%s %d %d %d\n", std::get<0>(t).first.c_str(), std::get<0>(t).second, std::get<0>(a), std::get<0>(w).second);
  return 0;
}
