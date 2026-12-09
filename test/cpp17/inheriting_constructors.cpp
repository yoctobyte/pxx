// using Base::Base: the base's constructors (not its default, copy or
// move ones, nor those the class declares itself) construct the derived
// class from the same arguments (unique_ptr's __uniq_ptr_data).
#include <stdio.h>

struct B {
  int v, w;
  B() : v(-1), w(-1) {}
  B(int x) : v(x), w(0) {}
  B(int x, int y) : v(x), w(y) {}
};
struct D : B {
  using B::B;
  int extra = 7;
  D(int x, int y) : B(x * 10, y * 10) {}   // hides B(int, int)
};

template <class T> struct TB { T v; TB(T x) : v(x) {} TB(T *p) : v(*p) {} };
template <class T> struct TD : TB<T> {
  using TB<T>::TB;
  TD(TD &&) = default;
};
template <class T> struct Holder { TD<T> m; Holder(T p) : m(p) {} };

struct Mv { int k; Mv(int x) : k(x) {} Mv(Mv &&o) : k(o.k + 100) {} };
struct MB { int k; MB(Mv &&m) : k(m.k) {} };
struct MD : MB { using MB::MB; };

int main() {
  D a(3);
  D b(1, 2);
  D c;
  int six = 6;
  TD<int> t(&six);
  Holder<int> h(4);
  MD md(Mv(5));
  D braced{8};
  printf("%d %d %d | %d %d | %d %d | %d %d %d %d\n", a.v, a.w, a.extra, b.v, b.w, c.v, c.extra,
         t.v, h.m.v, md.k, braced.v);
  return 0;
}
