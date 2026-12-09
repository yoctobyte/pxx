#include <stdio.h>
// libstdc++'s __conditional_t (an alias through a member alias template)
// in a member of a class instance: an expansion that came back unexpanded
// was resolved again until the stack ran out (std::pair, map, set).
// Assigning through that operator= waits on workstream B (the full form is
// in the ticket).
template <bool> struct cond { template <class T, class F> using type = F; };
template <> struct cond<true> { template <class T, class F> using type = T; };
template <bool B, class T, class F> using cond_t = typename cond<B>::template type<T, F>;
template <class T> struct big { static const bool value = sizeof(T) > 4; };
struct none {};
template <class T> struct P {
  T v;
  P(T x) : v(x) {}
  P &operator=(cond_t<big<T>::value, const P &, const none &> o) { v = o.v + 1; return *this; }
};
int main() {
  P<double> a(2.5);
  P<int> c(4);
  printf("%g %d\n", a.v, c.v);
  return 0;
}
