// dynamic_cast is the run-time check ([expr.dynamic.cast]): downcasts and
// cross casts go through libsupc++'s __dynamic_cast (null for a pointer
// that is not of the target, std::bad_cast for a reference), dynamic_cast
// <void *> is the complete object, and an upcast stays the static
// conversion. pxx lowered every dynamic_cast as a static cast:
// dynamic_cast<B *> of a Base * to an A was non-null (cmake's
// cmDyndepCollation, cmFileAPICodemodel's hasInstallRule; reported by pxx2).
#include <cstdio>
#include <typeinfo>
namespace dc {
struct Base { virtual ~Base () {} int x = 1; };
struct A : Base { int a = 2; };
struct B : Base { int b = 3; };
struct L { virtual ~L () {} int l = 4; };
struct R { virtual ~R () {} int r = 5; };
struct M : L, R { int m = 6; };
struct V { virtual ~V () {} int v = 7; };
struct V1 : virtual V { int v1 = 8; };
struct V2 : virtual V { int v2 = 9; };
struct VD : V1, V2 { int vd = 10; };
struct NP { int q; };
template <class T, class F> int count (F *const *v, int n) { int c = 0; for (int i = 0; i < n; i++) if (!dynamic_cast<T *> (v[i])) c++; return c; }
}
using namespace dc;
int main ()
{
  A a; B bb; M m; VD vd;
  Base *pa = &a, *pb = &bb, *pn = nullptr;
  std::printf ("%d %d %d\n", dynamic_cast<B *> (pa) != nullptr, dynamic_cast<A *> (pa) == &a, dynamic_cast<A *> (pn) == nullptr);
  if (A *q = dynamic_cast<A *> (pa)) std::printf ("a=%d\n", q->a);
  R *pr = &m;
  L *pl = dynamic_cast<L *> (pr);
  M *pm = dynamic_cast<M *> (pr);
  std::printf ("%d %d %d %d\n", pl == static_cast<L *> (&m), pm == &m, pl->l, pm->m);
  std::printf ("%d %d\n", dynamic_cast<void *> (pr) == (void *)&m, dynamic_cast<void *> (pn) == nullptr);
  V *pv = &vd;
  V2 *p2 = dynamic_cast<V2 *> (pv);
  VD *pd = dynamic_cast<VD *> (pv);
  std::printf ("%d %d %d\n", p2->v2, pd == &vd, dynamic_cast<V1 *> (p2)->v1);
  const Base *cb = pb;
  const B *cbb = dynamic_cast<const B *> (cb);
  std::printf ("%d\n", cbb->b);
  Base &rb = bb;
  B &r1 = dynamic_cast<B &> (rb);
  std::printf ("%d\n", r1.b);
  try {
    A &r2 = dynamic_cast<A &> (rb);
    std::printf ("no throw %d\n", r2.a);
  } catch (const std::bad_cast &) {
    std::printf ("bad_cast\n");
  }
  Base *all[] = { &a, &bb, &a };
  std::printf ("%d %d\n", count<A> (all, 3), count<B> (all, 3));
  Base *up = dynamic_cast<Base *> (&a);
  std::printf ("%d\n", up->x);
  return 0;
}
