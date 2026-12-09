// static_cast<T&&> of a same-type lvalue is the same object, not a value
// cast: std::forward and std::move of scalars, through a reference.
#include <stdio.h>
#include <utility>

template <class T> T &&fw(T &t) { return static_cast<T &&>(t); }
struct M { int v; };

template <class... A> struct H {
  template <class F> static long inv(F f, A... a) { return f(fw<A>(a)...); }
};
static long add(int a, int b, long c) { return a + b + c; }

int main() {
  int a = 5;
  int &&r = fw<int>(a);
  r = 7;
  M m{3};
  M &&mr = fw<M>(m);
  mr.v = 9;
  int b = 1;
  int &&c = std::move(b);
  c = 4;
  int &l = fw<int &>(a);
  l += 1;
  double d = 1.5;
  std::forward<double &>(d) *= 2;
  printf("%d %d %d %d %g\n", a, m.v, b, (int)std::forward<int &>(a), d);
  printf("%ld\n", H<int, int, long>::inv(add, 2, 3, 4L));
  return 0;
}
