// A static local initialized from a braced list and a lambda: the
// initializer's temporaries were destroyed after the guard, on every
// call, and from the second call on freed what was never built
// (free(): invalid pointer).
#include <stdio.h>
#include <functional>
#include <set>
#include <string>
#include <vector>
enum class TA { APPEND, PREPEND, AB };
struct AD {
  AD (std::string n) : Name (std::move (n)) {}
  AD (std::string n, TA t, int a) : Name (std::move (n)), Action (t), Arity (a) {}
  operator const std::string & () const { return Name; }
  std::string Name; TA Action; int Arity = 0;
};
static int look (std::vector<std::string> const &args, size_t index) {
  static std::set<AD, std::function<bool (const std::string &, const std::string &)>> d{
    { { "APPEND", TA::APPEND, 1 }, { "PREPEND", TA::PREPEND, 1 }, { "AB", TA::AB, 0 } },
    [] (const std::string &x, const std::string &y) { return x < y; } };
  auto it = d.find (args[index]);
  if (it == d.end ()) return -1;
  return it->Arity * 10 + (int) it->Action;
}
int main () {
  std::vector<std::string> a{ "x", "PREPEND", "AB", "nope" };
  printf ("%d %d %d\n", look (a, 1), look (a, 2), look (a, 3));
}
