// Argument-dependent lookup for unqualified calls: gcc value-range.h's
// inchash::add_vrange (vr, hstate) called from ipa-prop.cc; also joined with
// ordinary lookup, through std:: (swap of two vectors), an enum and a pointer,
// and through the namespaces of an argument class's bases at any depth,
// and the namespace enclosing an inline namespace ([namespace.def]/7).
#include <stdio.h>
#include <vector>
namespace inchash { class hash { public: int v = 0; int end() { return v; } }; }
class vrange { public: int k = 5; };
class value_range { vrange r; public: operator vrange &() { return r; } };
namespace inchash { extern void add_vrange(const vrange &, hash &, unsigned flags = 0); void add_vrange(const vrange &x, hash &h, unsigned) { h.v += x.k; } }
namespace ns { struct P { int x; }; enum E { E1 = 7 }; int pick(P) { return 1; } int ev(E e) { return (int)e; } int ptr(const P *p) { return p->x; } }
int pick(long) { return 2; }
namespace lib { struct base { int v = 3; }; int show(const base &b) { return b.v * 10; } template <class T> struct tb { T x; }; int peek(const tb<int> &t) { return t.x; } }
namespace lib3 { inline namespace v1 { struct S { int v = 4; }; } int show3 (const S &s) { return s.v * 10; } }
namespace app { struct mine : lib::base { }; struct deeper : mine { }; struct ti : lib::tb<int> { }; }
int main() {
  value_range vr; inchash::hash hs; add_vrange(vr, hs);
  ns::P p{9}; std::vector<int> a{1, 2}, b{3};
  swap(a, b);
  printf("%d %d %d %d %d %d %d\n", hs.end(), pick(p), pick(3L), ev(ns::E1), ptr(&p), (int)a.size(), b[1]);
  app::deeper dd; app::ti ti; ti.x = 4; lib3::S s3; printf("%d %d %d\n", show(dd), peek(ti), show3(s3));
  return 0; }
