// A closure type takes a braced list only as one element of its own type:
// std::set<T, std::function<...>> d{ { ... }, lambda } tied with the
// iterator-range constructor template (InputIt = the closure type).
// pxx said "ambiguous" (cmake's cmListCommand).
#include <stdio.h>
#include <functional>
#include <set>
#include <string>
struct AD {
  AD (std::string n) : Name (std::move (n)) {}
  AD (std::string n, int a) : Name (std::move (n)), Arity (a) {}
  operator const std::string & () const { return Name; }
  std::string Name; int Arity = 0;
};
int main () {
  std::set<AD, std::function<bool (const std::string &, const std::string &)>> d{
    { { "APPEND", 1 }, { "PREPEND", 1 }, { "AB", 0 } },
    [] (const std::string &x, const std::string &y) { return x < y; } };
  for (auto &e : d) printf ("%s:%d ", e.Name.c_str (), e.Arity);
  printf ("%zu\n", d.size ());
}
