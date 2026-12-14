// a function lvalue forwarded (std::pair's pair (U1 &&, U2 &&)) inside a
// function of the same type declared before: the two spellings of that
// type, a parameter's std::vector<std::string> as its instance and as a
// template-id, bind as one (cmake's cmSubcommandTable
// `{ "JSON"_s, HandleJSONCommand }` in cmStringCommand found no
// std::forward<F &>, stl_pair.h:902)
extern "C" int printf (const char *, ...);
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
class ES;
bool cmd (std::vector<std::string> const &args, ES &status);
struct Tab {
  using Command = bool (*) (std::vector<std::string> const &, ES &);
  using InitElem = std::pair<std::string_view, Command>;
  std::vector<InitElem> v;
  Tab (std::initializer_list<InitElem> init) : v (init) {}
  bool run (std::string_view k, std::vector<std::string> const &a, ES &s) const {
    for (auto &e : v) if (e.first == k) return e.second (a, s);
    return false;
  }
};
namespace {
bool HJ (std::vector<std::string> const &a, ES &) { return a.size () == 2; }
bool HR (std::vector<std::string> const &a, ES &) { return a.empty (); }
}
bool cmd (std::vector<std::string> const &args, ES &status) {
  static Tab const t { { std::string_view ("JSON"), HJ }, { std::string_view ("REGEX"), HR } };
  return t.run (args.empty () ? std::string_view ("REGEX") : std::string_view (args[0]), args, status);
}
int main () {
  std::vector<std::string> a {"JSON", "x"}, b;
  ES *s = nullptr;
  printf ("%d %d\n", (int) cmd (a, *s), (int) cmd (b, *s));
  return 0;
}
