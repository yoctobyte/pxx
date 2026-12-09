#include <stdio.h>
// member types reached through a specialization from outside the template:
// Vec<int>::iterator names the instance's typedef, and inside Vec the
// template's own name as an argument is the class (It<pointer, Vec>)
template <class I, class C> struct It {
  I p;
  I base() const { return p; }
  It &operator++() { ++p; return *this; }
  typename C::value_type &operator*() const { return *p; }
};
template <class L, class R, class C> bool operator!=(const It<L, C> &a, const It<R, C> &b) { return a.base() != b.base(); }
template <class T> struct Base { typedef T *pointer; typedef T value_type; };
template <class T> struct Vec : Base<T> {
  typedef typename Base<T>::pointer pointer;
  typedef typename Base<T>::value_type value_type;
  typedef It<pointer, Vec> iterator;
  T d[4];
  iterator begin() { iterator i; i.p = d; return i; }
  iterator end() { iterator i; i.p = d + 4; return i; }
};
int main() {
  Vec<int> v;
  for (int k = 0; k < 4; k++) v.d[k] = k * 10;
  Vec<int>::iterator i = v.begin();
  Vec<int>::pointer p = i.base();
  Vec<int>::value_type s = 0;
  for (; i != v.end(); ++i) s += *i;
  int t = 0;
  for (int x : v) t += x;
  printf("%d %d %d\n", *p, s, t);
  return 0;
}
