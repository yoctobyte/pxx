// equal to g++: in `c ? x : y` with a class operand and a pointer on the other side,
// the class conversions decide the type ([expr.cond]/4). libcody's
// `words.size () == 2 ? words[1] : u8"malformed error response"` is a std::string;
// pxx took the pointer side and sent the string to char * through operator string_view.
#include <string>
#include <vector>
#include <stdio.h>
struct node { int v; };
struct handle { node *p; operator node * () const { return p; } };
static std::string pick (const std::vector<std::string> &w) { return w.size () == 2 ? w[1] : "malformed"; }
static size_t len (const std::string &s) { return s.size (); }
int main () {
  std::vector<std::string> a { "x", "hello" }, b { "x" };
  std::string s = a.size () == 2 ? a[1] : "no";
  node n1 { 4 }, n2 { 5 };
  handle h { &n1 };
  node *q = a.empty () ? &n2 : h;          // the class converts to the pointer
  node *r = a.empty () ? nullptr : h;
  printf ("%s %s %s %zu %d %d\n", pick (a).c_str (), pick (b).c_str (), s.c_str (), len (b.empty () ? b[0] : "abc"), q->v, r->v);
  return 0;
}
