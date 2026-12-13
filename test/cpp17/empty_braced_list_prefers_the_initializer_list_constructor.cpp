// A braced list converted to std::initializer_list<E> beats every other
// list conversion of the same form ([over.ics.rank]/3.1). With `{}`, the
// initializer_list constructor and an explicit V (unsigned long) (the {}
// value-initializes the unsigned long) are both exact, so pxx called the
// direct-initialization ambiguous: llvm Mustache.cpp:69
// `AccessorValue ({})` with SmallVector's explicit SmallVector (size_t).
#include <initializer_list>
#include <stdio.h>
struct V {
  int k;
  V () : k (0) {}
  explicit V (unsigned long n) : k (1 + (int) n * 0) {}
  V (std::initializer_list<int> l) : k (10 + (int) l.size ()) {}
  V (const V &o) : k (3) {}
  V (V &&o) : k (4) {}
};
struct W {
  int k;
  W (double d) : k (1) {}
  W (std::initializer_list<long> l) : k (20 + (int) l.size ()) {}
};
struct T {
  V a;
  T () : a ({}) {}
};
int f (V v) { return v.k; }
int main () {
  T t;
  V b ({});
  V c ({7});
  W w ({5});
  printf ("%d %d %d %d\n", t.a.k, b.k, c.k, w.k);
}
