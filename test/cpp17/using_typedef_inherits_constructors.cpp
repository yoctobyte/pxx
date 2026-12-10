// equal to g++: using parent::parent with parent a typedef of a concrete
// template instance inherits its constructors (gcc rtl-ssa def_mux)
#include <cstddef>
#include <stdio.h>
struct A { int a; }; struct B { int b; };
template <class T1, class T2> class pm { public: pm () = default; pm (std::nullptr_t) : p (nullptr) {} pm (int) : p (&p) {} void *p; };
class d1 : public pm <A, B> { using parent = pm <A, B>; using parent::parent; public: int one () const { return p == nullptr; } };
class d2 : public pm <A, B> { public: using parent = pm <A, B>; using parent::parent; int one () const { return p == nullptr; } };
class d3 : public pm <A, B> { public: using pm <A, B>::pm; int one () const { return p == nullptr; } };
int main () { d1 a = nullptr; d2 b = nullptr; d3 c = nullptr; d1 e (3); printf ("%d %d %d %d\n", a.one (), b.one (), c.one (), e.one ()); return 0; }
