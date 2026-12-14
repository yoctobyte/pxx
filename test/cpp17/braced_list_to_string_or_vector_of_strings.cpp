// A braced list of strings converts to std::vector<std::string>, not to
// std::string: no string constructor takes { s1, s2 } (the
// initializer_list<char> one needs chars, the const char * and iterator
// templates do not fit). pxx took basic_string's (initializer_list<_CharT>,
// const _Alloc & = _Alloc ()) as fitting untested (two parameters, one
// defaulted), and cmake's cmSystemTools::RunSingleCommand ({ a, b, "x" },
// ...) was ambiguous with its std::vector<std::string> overload.
#include <stdio.h>
#include <string>
#include <vector>
static int run (const std::string &s, int *o = nullptr) { return 1; }
static int run (std::vector<std::string> const &v, int *o = nullptr) { return 10 + (int) v.size (); }
int main () {
  std::string a = "x", b = "y";
  printf ("%d %d\n", run ({ a, b, "pkg" }), run ({ a, b }));
}
