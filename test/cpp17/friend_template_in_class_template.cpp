// A friend function template defined in a class template (the deque
// iterator's operator- between iterators of different constness), next
// to a plain hidden friend of the same name. Each instance gets its own
// template; the injected class name stands for the instance only.
#include <stdio.h>

template <typename T, typename R, typename P> struct It {
  typedef It _Self;
  P cur;
  friend long operator-(const _Self &x, const _Self &y) { return x.cur - y.cur; }
  template <typename R2, typename P2>
  friend long operator-(const _Self &x, const It<T, R2, P2> &y) { return (x.cur - y.cur) * 10; }
  friend bool operator==(const _Self &x, const _Self &y) { return x.cur == y.cur; }
};

template <typename T> struct Impl { It<T, T &, T *> start, finish; };
template <typename T> struct D {
  Impl<T> m;
  unsigned long size() const { return this->m.finish - this->m.start; }
};

int main() {
  int a[5];
  D<int> d;
  d.m.start.cur = a;
  d.m.finish.cur = a + 3;
  It<int, const int &, const int *> c{a + 1};
  printf("%lu %d %ld\n", d.size(), (int)(d.m.start == d.m.start), d.m.finish - c);
  return 0;
}
