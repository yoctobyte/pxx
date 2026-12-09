#include <stdio.h>
#include <initializer_list>
// std::initializer_list: constructors preferred for a braced list, a
// braced function argument; default member initializers in class template
// instances (never run) and in aggregates with omitted members ({0})
struct V { int s = 0; V(std::initializer_list<int> l) { for (int x : l) s += x; } V(int a, int b) : s(a * b) {} };
template <class T> struct TV { T s = 0; int n = 0; TV(std::initializer_list<T> l) { for (T x : l) { s += x; n++; } } };
int sum(std::initializer_list<int> l) { int s = 0; for (int x : l) s += x; return s + (int)l.size(); }
struct B { int s = 5; int t; int u = 7; };
template <class T> struct A { T s = sizeof(T); T w[2] = {3, 4}; };
template <class T> struct AC { T s = 9; AC(int) {} };
struct C { B b; int z = 3; };
int main() {
  V a = {1, 2, 3};
  V b{4, 5};
  V p(4, 5);
  TV<int> c = {6, 7};
  TV<double> d{1.5, 2.5, 3.0};
  printf("%d %d %d %d %d %.1f %d %d\n", a.s, b.s, p.s, c.s, c.n, d.s, sum({1, 1}), sum({}));
  B b1; A<double> a1; B c1{}; B d1{1}; B e1 = {1, 2}; C f1{}; AC<long> g1(0);
  printf("%d %d %d %d %d %d %d %d %d %d %d %ld\n", b1.s, (int)a1.s, (int)a1.w[1], c1.s, c1.u, d1.s, d1.u, e1.t, e1.u, f1.b.u, f1.z, g1.s);
  return 0;
}
