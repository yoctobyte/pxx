// equal to g++: member variable templates of a class template instance,
// in a constructor's default template arguments and qualified from outside
#include <type_traits>
#include <stdio.h>
template <class... Ts> struct V {
  template <class T> static constexpr bool not_self = !std::is_same_v <std::remove_cv_t <std::remove_reference_t <T> >, V>;
  template <class T> static constexpr int idx = std::is_same_v <std::remove_reference_t <T>, double> ? 1 : 0;
  template <class T, typename = std::enable_if_t <not_self <T> > > using acc = std::conditional_t <idx <T> == 1, double, int>;
  int which;
  template <class T, typename Tj = acc <T &&>, typename = std::enable_if_t <std::is_constructible_v <Tj, T> > >
  V (T &&) : which (idx <T>) { }
};
int main () { V <int, double> a (2.5), b (3);
  printf ("%d %d %d %d\n", a.which, b.which, (int) V <int>::not_self <int>, (int) V <int>::idx <double &>); return 0; }
