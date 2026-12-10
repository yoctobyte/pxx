// equal to g++: is_constructible sees constructor templates, explicit ones
// included (direct-initialization), in a class template's instance named
// before it is used, through a private-by-default class's public section
// (libstdc++ __shared_ptr's `explicit __shared_ptr(_Yp*)`)
#include <type_traits>
#include <stdio.h>
template <class T, class Y> struct ok : std::is_convertible <Y *, T *>::type { };
template <class T> class P {
public:
  template <class Y> using Safe = typename std::enable_if <ok <T, Y>::value>::type;
  T *p;
  template <class Y, typename = Safe <Y> > explicit P (Y *q) : p (q) {}
};
struct A { explicit A (int *) {} };
struct B { template <class Y> B (Y *) {} };
struct C { template <class Y> explicit C (Y *) {} };
struct D { D (int *) {} };
class E { template <class Y> E (Y *) {} };
int main () {
  printf ("%d %d %d\n", (int) std::is_constructible <P <long>, long *>::value, (int) std::is_constructible <P <long>, double *>::value,
    (int) std::is_convertible <long *, P <long> >::value);
  int i = 4; P <int> a (&i);
  printf ("%d %d %d\n", *a.p, (int) std::is_constructible <P <int>, int *>::value, (int) std::is_constructible <P <int>, double *>::value);
  printf ("%d %d %d %d %d\n", (int) std::is_constructible <A, int *>::value, (int) std::is_constructible <B, int *>::value,
    (int) std::is_constructible <C, int *>::value, (int) std::is_constructible <D, int *>::value, (int) std::is_constructible <E, int *>::value);
  return 0;
}
