// SPDX-License-Identifier: Zlib
// `return local;` where the local's class differs from the return type: the
// local is moved into the return type's converting constructor
// ([class.copy.elision]/3, CWG1579). gcc timevar.cc returns a
// unique_ptr<json::array> as a unique_ptr<json::value>. A local of a class
// derived from the return type stays an lvalue in C++17 (the base slice is
// copied). Output is compared with g++.
#include <cstdio>
#include <memory>

struct B { virtual ~B () {} virtual int v () const { return 1; } };
struct D : B { int v () const override { return 7; } };

std::unique_ptr<B> make () { auto d = std::make_unique<D> (); return d; }

struct Src { int n; };
struct Dst {
  int how, n;
  Dst (const Src &s) : how (1), n (s.n) {}
  Dst (Src &&s) : how (2), n (s.n) {}
};
Dst conv () { Src s {5}; return s; }

struct Base {
  int how = 0;
  Base () {}
  Base (const Base &) : how (1) {}
  Base (Base &&) : how (2) {}
};
struct Derived : Base { int extra = 9; };
Base slice () { Derived d; return d; }

int main () {
  std::unique_ptr<B> p = make ();
  Dst d = conv ();
  Base b = slice ();
  printf ("%d %d %d %d\n", p->v (), d.how, d.n, b.how);
  return 0;
}
