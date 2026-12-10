// Argument-dependent lookup for unqualified calls: gcc value-range.h's
// inchash::add_vrange (vr, hstate) called from ipa-prop.cc; also joined with
// ordinary lookup, through std:: (swap of two vectors), an enum and a pointer.
#include <stdio.h>
#include <vector>
namespace inchash { class hash { public: int v = 0; int end() { return v; } }; }
class vrange { public: int k = 5; };
class value_range { vrange r; public: operator vrange &() { return r; } };
namespace inchash { extern void add_vrange(const vrange &, hash &, unsigned flags = 0); void add_vrange(const vrange &x, hash &h, unsigned) { h.v += x.k; } }
namespace ns { struct P { int x; }; enum E { E1 = 7 }; int pick(P) { return 1; } int ev(E e) { return (int)e; } int ptr(const P *p) { return p->x; } }
int pick(long) { return 2; }
int main() {
  value_range vr; inchash::hash hs; add_vrange(vr, hs);
  ns::P p{9}; std::vector<int> a{1, 2}, b{3};
  swap(a, b);
  printf("%d %d %d %d %d %d %d\n", hs.end(), pick(p), pick(3L), ev(ns::E1), ptr(&p), (int)a.size(), b[1]);
  return 0; }
