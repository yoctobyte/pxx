// `using parent::parent;` with parent an alias of a dependent base inherits
// its constructors; inherited constructors (and constructor templates)
// convert implicitly, as gcc iterator-utils list_iterator does to build
// iterator_range<use_iterator> { m_first_use, nullptr } (rtl-ssa).
#include <stdio.h>
template <typename T> struct ir { ir () = default; ir (const T &b, const T &e) : mb (b), me (e) { } T mb, me; };
template <typename T> class wi { public: wi () = default; template <typename... Ts> wi (Ts... args) : m_contents (args...) { } T operator* () const { return m_contents; } protected: T m_contents; };
template <typename T> class wj { public: wj () = default; wj (const T &c) : m_contents (c) { } T operator* () const { return m_contents; } protected: T m_contents; };
template <typename T, T *(T::*Next) () const> class li : public wi<T *> { using parent = wi<T *>; public: using parent::parent; };
template <typename T> class lj : public wj<T *> { typedef wj<T *> parent; public: using parent::parent; };
struct ui { int k; ui *nx; ui *next () const { return nx; } };
using uit = li<ui, &ui::next>;
struct si { ui *first; ir<uit> all () const { return { first, nullptr }; } ir<lj<ui>> alj () const { return { first, nullptr }; } };
int main () { ui a{5, nullptr}; si s{&a}; ir<uit> r = s.all (); ir<lj<ui>> q = s.alj (); uit x = &a; uit y (x); lj<ui> z (&a);
  printf ("%d %d %d %d %d\n", (*r.mb)->k, (*r.me) == nullptr, (*q.mb)->k, (*y)->k, (*z)->k); }
