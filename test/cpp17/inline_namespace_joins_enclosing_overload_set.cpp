// [namespace.def]/7: an inline namespace's members are members of the
// enclosing namespace, so `s::rot (...)` sees both s's own rot and the
// one in s::v2. pxx looked into the inline namespace only when s itself
// had no rot: std::rotate found pstl's rotate (ExecutionPolicy &&, ...)
// in std and never the three-iterator one in std::_V2, and every
// std::rotate (and std::stable_sort, through __merge_without_buffer)
// call had no viable function.
#include <algorithm>
#include <cstdio>
#include <vector>
namespace s {
  template<class P, class I> int rot (P &&, I, I, I) { return -1; }
  inline namespace v2 { template<typename I> I rot (I a, I m, I e) { return m; } }
  int g (int) { return 1; }
  inline namespace v2 { int g (double) { return 2; } inline namespace v3 { int g (const char *) { return 3; } } }
  int h () { return g (2.5) * 10 + g ("x"); }
}
int main () {
  int x[3] = { 1, 2, 3 };
  int *r = s::rot (x, x + 1, x + 3);
  std::vector<int> v { 1, 2, 3, 4, 5 };
  auto m = std::rotate (v.begin (), v.begin () + 2, v.end ());
  std::vector<int> w { 5, 3, 9, 1, 3, 7 };
  std::stable_sort (w.begin (), w.end ());
  printf ("%d %d %d %d %d | ", *r, s::g (1), s::g (1.5), s::g ("y"), s::h ());
  for (int i : v) printf ("%d", i);
  printf (" %d | ", (int) (m - v.begin ()));
  for (int i : w) printf ("%d", i);
  printf ("\n");
}
