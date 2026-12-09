// equal to g++: a non-type template argument naming a function or a
// variable's address is that entity, not 0: each callback its own instance,
// mangled XadL_Z...E (gcc hash_table::traverse<Arg, Callback>, btfout.cc)
#include <stdio.h>
int add_cb (int *slot, int c) { return *slot + c; }
int mul_cb (int *slot, int c) { return *slot * c; }
template <typename A, int (*Cb)(int *, A)> int call1 (A a) { int v = 5; return Cb (&v, a); }
template <typename A, int (*Cb)(int *, A)> int call2 (A a) { return call1<A, Cb> (a); }
struct S {
  template <typename A, int (*Cb)(int *, A)> int m1 (A a) { int v = 7; return Cb (&v, a); }
  template <typename A, int (*Cb)(int *, A)> int m2 (A a) { return m1<A, Cb> (a); }
};
int g = 40;
template <int *P> int rd () { return *P + 2; }
template <typename T> struct ht {
  T slots[3];
  template <typename Arg, int (*Callback) (T *, Arg)> int traverse (Arg a) {
    int s = 0; for (int i = 0; i < 3; i++) s += Callback (&slots[i], a); return s; }
};
int main () {
  S s;
  printf ("%d %d %d %d\n", call1<int, add_cb> (1), call2<int, add_cb> (2), s.m1<int, add_cb> (3), s.m2<int, add_cb> (4));
  printf ("%d %d %d\n", call1<int, mul_cb> (3), call2<int, mul_cb> (4), rd<&g> ());
  ht<int> h; h.slots[0] = 1; h.slots[1] = 2; h.slots[2] = 3;
  printf ("%d %d\n", h.traverse<int, add_cb> (10), h.traverse<int, mul_cb> (10));
  return 0;
}
