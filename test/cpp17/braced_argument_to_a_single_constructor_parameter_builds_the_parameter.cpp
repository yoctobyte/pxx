// `T x ({a, b})` where a user constructor takes the list itself (its one
// parameter a const std::vector<...> &) builds the vector. pxx took the
// list as making a T for the implicit move constructor, whenever the class
// declares no copy, move or initializer_list constructor, and building a G
// from three elements found no viable constructor (llvm, reported by pxx2;
// UnicodeNameToCodepoint.cpp:413 `std::optional` from a braced list).
// gcc's `scalar_cond_masked_key pred_cond ({ cond, 1 })` still goes that way.
#include <vector>
#include <string>
#include <stdio.h>
struct G { int n; G(const std::vector<std::string> &l) : n((int) l.size()) {} };
struct H { int n; H(const std::vector<int> &l) : n((int) l.size()) {} };
struct K { int n; K(const std::vector<std::string> &l, int x) : n((int) l.size() + x) {} };
int f(const std::vector<std::string> &l) { return (int) l.size(); }
struct P { int a, b; P (int x, int y) : a (x), b (y) {} };
int g2 () { P p ({3, 4}); return p.a * 10 + p.b; }
int main() {
  H h({1, 2, 3});
  printf("%d\n", h.n);
  printf("%d\n", f({"a", "b"}));
  K k({"a", "b"}, 5);
  printf("%d\n", k.n);
  G g({"C", "CXX", "NONE"});
  printf("%d %d\n", g.n, g2 ());
}
