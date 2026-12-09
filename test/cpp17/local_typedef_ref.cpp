// Block-scope typedefs share the declarator path with variables. Sema used
// to initialize them as objects, so a reference typedef stopped with "a
// reference without an initializer" (libstdc++'s __fill_a1, reached by any
// std::vector), and the emitter printed them as locals.
#include <stdio.h>
template <bool B, class A, class C> struct cond { typedef A type; };
template <class A, class C> struct cond<false, A, C> { typedef C type; };
template <class T> void fill(T *p, int n, const T &value) {
  const bool small = sizeof(T) <= 8;
  typedef typename cond<small, const T, const T &>::type U;
  U val(value);
  for (int i = 0; i < n; i++) p[i] = val;
}
struct Big { long a, b, c; };
int main() {
  typedef const int &R;
  typedef Big B2;
  int x = 5;
  R r(x);
  B2 b2{4, 5, 6};
  int a[3];
  fill(a, 3, 7);
  Big b[2];
  fill(b, 2, b2);
  printf("%d %d %ld %ld\n", r, a[2], b[1].c, (long)sizeof(B2));
  return 0;
}
