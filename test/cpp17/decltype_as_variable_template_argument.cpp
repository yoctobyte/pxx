// equal to g++: decltype(expr) as a variable template's argument is resolved before
// mangling (is_same_v<decltype (v = 2), V<double> &>, std::variant's assignment)
#include <type_traits>
#include <stdio.h>
template <class T> struct V {
  T val {};
  template <class U> V &operator= (U &&x) { val = (T) x; return *this; }
  template <class U> std::enable_if_t <true, V &> set (U &&x) { val = (T) x; return *this; }
  V &plain (int x) { val = x; return *this; }
};
struct W { template <class U> W &operator= (U &&) { return *this; } };
int main () { V <double> v; W w;
  printf ("%d %d %d %d %d\n", (int) std::is_same_v <decltype (v = 2), V <double> &>, (int) std::is_same_v <decltype (v.set (2)), V <double> &>,
    (int) std::is_same_v <decltype (v.plain (2)), V <double> &>, (int) std::is_same_v <decltype (w = 2), W &>, (int) std::is_same_v <decltype (v.operator= (2)), V <double> &>); return 0; }
