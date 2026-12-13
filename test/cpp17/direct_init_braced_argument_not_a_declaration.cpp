// `T x (U (a), {});` is an object definition: a parameter-declaration
// never starts with `{` ([dcl.ambig.res]). pxx committed to a function
// declarator (`U (a)` reads as a parameter named a) and stopped at the
// braced list: jsoncpp's json_reader.cpp
// `String doc (std::istreambuf_iterator<char> (is), {});`. Its {} is then a
// non-deduced context: the range constructor's InputIt comes from the first
// argument alone ([temp.deduct.call]/1), and {} converts to it.
#include <cstdio>
#include <iterator>
#include <sstream>
#include <string>
struct P { int a, b; P (int x, int y) : a (x), b (y) {} };
struct W { int n; };
struct It { int v; It () : v (0) {} It (int x) : v (x) {} };
template<class I> int dist (I a, I b) { return a.v - b.v; }
struct Q { P p; W w; Q (P p0, W w0) : p (p0), w (w0) {} };
int main () {
  std::istringstream is ("hello world");
  std::string doc (std::istreambuf_iterator<char> (is), {});
  int k = 4;
  Q q (P (k, 2), {9});
  printf ("%s %zu | %d %d %d | %d\n", doc.c_str (), doc.size (), q.p.a, q.p.b, q.w.n, dist (It (5), {}));
}
