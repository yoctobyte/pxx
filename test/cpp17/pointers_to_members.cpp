// Pointers to members: the T (C::*pm) declarator in a block, &C::m for data
// members and member functions (virtual ones too), .* and ->*, calls through
// them, a base member on a derived object, null, bool and equality, and a
// member function as a template argument (gcc iterator-utils list_iterator
// `(m_contents->*Next) ()`, gimple-ssa-warn-restrict `(this->*detect_overlap) ()`).
#include <stdio.h>
struct pp { int v; int w; int get () const { return v; } int add (int k) { v += k; return v; } virtual int vf (int k) { return k + 1; } };
struct qq : pp { int vf (int k) override { return k + 100; } };
struct base0 { int pad[3]; }; struct dd : base0, pp { };
struct ui { int k; ui *nx; ui *next () const { return nx; } };
template <typename T, T *(T::*Next) () const> struct li { T *c; li &operator++ () { c = (c->*Next) (); return *this; } };
struct sel { int (pp::*op) (int); bool (sel::*pred) () const; bool yes () const { return true; } };
int main () {
  pp q; q.v = 9; q.w = 4; pp *p = &q;
  int (pp::*f) () const = &pp::get; int pp::*d = &pp::v; int pp::*e = &pp::w;
  printf ("%d %d %d %d\n", (q.*f) (), (p->*f) (), q.*d, p->*e);
  q.*e = 7; p->*d += 1; printf ("%d %d\n", q.v, q.w);
  int (pp::*g) (int) = &pp::add; printf ("%d\n", (q.*g) (5));
  int (pp::*h) (int) = &pp::vf; qq r; pp *rp = &r; printf ("%d %d\n", (q.*h) (1), (rp->*h) (1));
  dd x; x.v = 33; x.w = 44; printf ("%d %d %d\n", x.*d, (x.*f) (), (&x)->*e);
  int (pp::*z) () const = nullptr; int pp::*zd = nullptr;
  printf ("%d %d %d %d %d %d\n", z == nullptr, f != nullptr, !zd, d ? 1 : 0, f == &pp::get, d == e);
  ui b{6, nullptr}; ui a{5, &b}; li<ui, &ui::next> it{&a}; ++it; printf ("%d\n", it.c->k);
  sel s{&pp::add, &sel::yes}; printf ("%d %d\n", (q.*s.op) (2), (s.*s.pred) ());
}
