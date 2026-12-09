// A variadic member template defined out of line (vector::emplace_back in
// vector.tcc): the definition is the in-class declaration's.
#include <stdio.h>

template <class T> struct V {
  T v = 0;
  int n = 0;
  template <class... A> T &emp(A &&...a);
  int arr(const int (&x)[3]);
};

template <class T> template <class... A> T &V<T>::emp(A &&...a) {
  v = T(a...);
  n = (int)sizeof...(A);
  return v;
}

template <class T> int V<T>::arr(const int (&x)[3]) { return x[0] + x[2]; }

struct P { int a, b; P(int x, int y) : a(x), b(y) {} };

int main() {
  V<int> x;
  int r = x.emp(5);
  V<long> y;
  long q = y.emp(7L);
  int k[3] = {1, 2, 3};
  printf("%d %ld %d %d\n", r, q, x.n, x.arr(k));
  return 0;
}
