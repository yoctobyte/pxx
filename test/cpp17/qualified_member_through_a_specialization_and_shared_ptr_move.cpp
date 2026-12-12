// `this->B<T>::operator= (r)` in a class template names the base
// specialization's member; the qualifier was dropped, the derived
// operator= called itself, and std::shared_ptr's move assignment
// (`a = std::shared_ptr<X> (...)`, `a = std::move (t)`) overflowed the
// stack. Also `e.B<int>::f ()` outside a template.
#include <stdio.h>
#include <memory>
#include <utility>
struct X { int v; X (int a) : v (a) {} virtual ~X () {} };
template <class T> struct PT { int v = 0; int n = 0; PT &operator= (PT &&r) { v = r.v; n = 1; return *this; } int f () const { return 7; } };
template <class T> struct ST : PT<T> {
  ST &operator= (ST &&r) { this->PT<T>::operator= (static_cast<ST &&> (r)); this->n += 10; return *this; }
  int f () const { return 8; }
};
template <class T> struct SU : PT<T> {
  SU &operator= (SU &&r) { PT<T>::operator= (static_cast<SU &&> (r)); this->n += 20; return *this; }
};
int main () {
  std::shared_ptr<const X> a; a = std::shared_ptr<const X> (new X (5));
  std::shared_ptr<int> p, t (new int (6)); p = std::move (t);
  ST<int> c, d; d.v = 4; c = static_cast<ST<int> &&> (d);
  SU<int> e, f; f.v = 5; e = static_cast<SU<int> &&> (f);
  printf ("%d %d %d %d %d %d %d %d\n", a->v, *p, t == nullptr, c.v, c.n, e.v, e.n, c.PT<int>::f () + c.f ());
}
