// A braced list or a scalar converted to a parameter whose type is a closed
// template-id (const T1 & of pair<pair<unsigned, unsigned>, ...>, T1 as
// written): the instance it names (gcc tree-vect-slp vperm.quick_push
// ({{p.first, vi}, vl})); a list against a P with nothing to deduce is a
// non-deduced context; and a function template taking a template-id by
// value (pxx2's reduction of gcc rtl-ssa restrict_movement_for_uses).
#include <stdio.h>
#include <utility>
template <class A> struct P { A a, b; };
template <class T> struct S { T t; int k; template <class U = int> S (const T &x, int y) : t (x), k (y) { } };
template <unsigned N, class C> struct pv { C c[N]; pv () = default; template <class... Cs> pv (const Cs &... cs) : c { C (cs)... } { } };
typedef std::pair<std::pair<unsigned, unsigned>, unsigned> E;
typedef std::pair<std::pair<unsigned, unsigned>, pv<1, unsigned long>> F;
void push (const E &e) { printf ("%u %u %u\n", e.first.first, e.first.second, e.second); }
void pushf (const F &e) { printf ("%u %u %lu\n", e.first.first, e.first.second, e.second.c[0]); }
template <class T> struct sl { T *b; unsigned n; };
struct Uu { int k; }; struct ig { };
template <class Q> int g1 (sl<Uu> u, Q) { return (int) u.n; }
template <class Q> int g4 (const sl<Uu> &u, Q) { return (int) u.n + 20; }
int main () {
  unsigned a = 3, b = 4, vl = 9;
  S<P<unsigned>> s ({3, 4}, 5);
  E e = {{a, 0}, b};
  push (e); push ({{a, 0}, b + 1});
  pushf ({{a, b}, vl});
  sl<Uu> sv{nullptr, 1};
  printf ("%u %d %d %d\n", s.t.b, s.k, g1 (sv, ig ()), g4 (sv, ig ()));
}
