// a static member function's implied object parameter is neither better nor
// worse than a non-static one's ([over.match.best]/1), so the arguments decide:
// cmake's EscapeForShell(str, true) against static EscapeForShell(str, int)
#include <cstdio>
#include <string>
#include <string_view>
struct C {
  int E(std::string_view s, bool a = false, bool b = false) const { return 1; }
  static int E(std::string_view s, int flags) { return 2; }
  int F(int) { return 3; }
  static int F(long) { return 4; }
  int m(const std::string& s) { return this->E(s, true) * 10 + this->E(s, 7); }
};
int main() {
  C c; std::string s = "x"; const C& k = c;
  std::printf("%d %d %d\n", c.m(s), k.E(s, true), C::E(s, 3));
  std::printf("%d %d\n", c.F(1), c.F(1L));
  return 0;
}
