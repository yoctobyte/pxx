// equal to g++: a partial specialization of a member class template, matched
// from a member function template's SFINAE inside an instance, is taken
// (void_t in its arguments; libstdc++ __shared_ptr's __has_esft_base)
#include <type_traits>
#include <stdio.h>
template <class T, int L> struct sp {
  template <class Y, class = void> struct has : std::false_type { };
  template <class Y> struct has <Y, std::void_t <typename Y::tag> > : std::true_type { };
  template <class Y, class Y2 = typename std::remove_cv <Y>::type>
  typename std::enable_if <has <Y2>::value, int>::type with (Y *) { return 1; }
  template <class Y, class Y2 = typename std::remove_cv <Y>::type>
  typename std::enable_if <!has <Y2>::value, int>::type with (Y *) { return 2; }
  int go (T *p) { return with (p); }
};
struct A { typedef int tag; };
int main () { sp <int, 1> a; sp <A, 1> b; printf ("%d %d %d %d\n", a.go (0), b.go (0), (int) sp <int, 1>::has <A>::value, (int) sp <int, 1>::has <int>::value); return 0; }
