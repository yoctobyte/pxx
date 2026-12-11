// equal to g++: a class-typed c ? x : y is constructed in place (a variable, a return
// value, a reference argument), and std::initializer_list<std::string>'s backing array
// holds strings. Copied bitwise from a temporary, a std::string kept its short-string
// pointer into it (free(): invalid size); the array was emitted as int [n]
// (std::vector<std::string> v { "x", "hello" }: std::bad_alloc).
#include <string>
#include <vector>
#include <stdio.h>
static std::string pick (const std::vector<std::string> &w) { return w.size () == 2 ? w[1] : "malformed"; }
static size_t len (const std::string &s) { return s.size (); }
int main () {
  std::vector<std::string> a { "x", "hello" }, b { std::string ("y") };
  std::initializer_list<std::string> il = { "p", "q" };
  std::vector<std::string> c (il);
  bool t = true;
  std::string s1 = t ? a[1] : "no", s2 = !t ? a[1] : "no";
  printf ("%zu %s %s | %s %s | %zu %s | %s %s | %zu %zu\n", a.size (), a[0].c_str (), a[1].c_str (),
          pick (a).c_str (), pick (b).c_str (), c.size (), c[1].c_str (), s1.c_str (), s2.c_str (),
          len (b.empty () ? b[0] : "abc"), len (t ? a[1] : "z"));
  return 0;
}
