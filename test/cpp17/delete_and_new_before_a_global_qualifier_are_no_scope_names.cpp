// `delete ::std::get<k>(args)` and `new ::std::string (...)`: `delete` and
// `new` are no scope names before `::` (googlemock's DeleteArg action)
#include <cstdio>
#include <string>
#include <tuple>
struct D { ~D () { std::printf ("dtor\n"); } };
template <int k, typename T> void del (T args) { delete ::std::get<k>(args); }
template <int k, typename T> void del2 (T args) { delete std::get<k> (args); }
int main () {
  D *p = new D;
  del<0> (std::make_tuple (p));
  del2<0> (std::make_tuple (new D));
  std::string *s = new ::std::string ("made");
  std::printf ("%s\n", s->c_str ());
  delete ::std::get<0> (std::make_tuple (s));
  int *a = new int[3];
  delete[] ::std::get<0> (std::make_tuple (a));
  std::printf ("done\n");
}
