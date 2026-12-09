// Friends defined in a class template, found by argument-dependent lookup
// (libstdc++'s iterator operator== / operator!=), and member function
// templates of a class template that has a partial specialization
// (std::allocator's converting constructor beside allocator<const T>).
#include <stdio.h>
#include <memory>

namespace ns {
template <class T> struct It {
  T *p;
  It &operator++() { ++p; return *this; }
  T &operator*() const { return *p; }
  friend bool operator==(const It &x, const It &y) { return x.p == y.p; }
  friend bool operator!=(const It &x, const It &y) { return x.p != y.p; }
};
template <class T> struct C {
  T d[3];
  typedef It<T> iterator;
  iterator begin() { return iterator{d}; }
  iterator end() { return iterator{d + 3}; }
};
}

template <class T> class A {
public:
  int tag;
  A() : tag(1) {}
  A(const A &o) : tag(o.tag) {}
  template <class U> A(const A<U> &o) : tag(o.tag + 10) {}
  template <class U> int g(U u) { return (int)sizeof(u) + tag; }
};
template <class T> class A<T *> { public: int tag = 7; };
template <class T> class A<const T>;

int main() {
  ns::C<int> c{{1, 2, 3}};
  int s = 0;
  for (int x : c) s += x;
  ns::C<long> cl{{4, 5, 6}};
  long sl = 0;
  for (long x : cl) sl += x;
  ns::It<int> a{c.d}, b{c.d};
  printf("%d %ld %d %d\n", s, sl, (int)(a == b), (int)(a != b));

  A<int> ai;
  A<long> al(ai);
  A<char *> ap;
  printf("%d %d %d %d\n", al.tag, al.g(1), al.g('x'), ap.tag);

  std::allocator<int> sa;
  std::allocator<long> sb(sa);
  long *q = sb.allocate(2);
  q[0] = 40; q[1] = 2;
  printf("%ld\n", q[0] + q[1]);
  sb.deallocate(q, 2);
  return 0;
}
