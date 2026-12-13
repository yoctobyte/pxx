// std::sort on a vector<std::string> (and friends): partial ordering's
// synthesized types reach allocator_traits through __alloc_rebind<A, U>,
// an alias it cannot resolve over them. Keyed by its handle, every copy
// was a new allocator_traits instance whose members made another: the
// compile never finished (cmake: nine units).
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
int main () {
  std::vector<std::string> k { "pear", "apple", "fig", "banana" };
  std::sort (k.begin (), k.end ());
  std::sort (k.begin (), k.end (), [] (const std::string &a, const std::string &b) { return a.size () != b.size () ? a.size () < b.size () : a < b; });
  auto it = std::lower_bound (k.begin (), k.end (), std::string ("kiwi"), [] (const std::string &a, const std::string &b) { return a.size () < b.size (); });
  for (const auto &s : k) printf ("%s ", s.c_str ());
  printf ("| %d\n", (int) (it - k.begin ()));
}
