#include <cstdio>
template <class D, class It, class V> struct base {
  using reference = V &;
  It I;
  base(It i) : I(i) {}
};
template <class T> struct VI : base<VI<T>, T *, const T> {
  explicit VI(T *p) : VI::base(p) {}
  typename VI::reference operator*() const { return *this->I; }
};
int main() { long a = 41; VI<long> v(&a); int i = 41; std::printf("%d %d\n", (int)(i == *v), (int)sizeof(*v)); }
