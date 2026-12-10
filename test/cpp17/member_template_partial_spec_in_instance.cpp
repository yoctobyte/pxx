// equal to g++: a partial specialization of a member class template declared
// in a class template applies in its instances (libstdc++ __shared_count's
// __not_alloc_shared_tag SFINAE)
#include <stdio.h>
#include <utility>
template <class A> struct tag { };
template <int L> struct cnt {
  template <class T> struct not_tag { using type = void; };
  template <class A> struct not_tag<tag<A>> { };
  int which;
  template <class P> explicit cnt (P p) : which (0) {}
  template <class P, class D> cnt (P p, D d) : which (3) {}
  template <class P, class D, class Al, class = typename not_tag<D>::type>
  cnt (P p, D d, Al a) : which (1) {}
  template <class T, class Al, class... Args>
  cnt (T *&p, tag<Al> t, Args &&... args) : which (2) {}
};
template <class T> struct sp {
  T *ptr;
  cnt<2> rc;
  template <class Al, class... Args>
  sp (tag<Al> t, Args &&... args) : ptr (), rc (ptr, t, std::forward<Args> (args)...) {}
};
int main () {
  sp<int> s (tag<char>{}, 5);
  printf ("%d\n", s.rc.which);
  return 0;
}
