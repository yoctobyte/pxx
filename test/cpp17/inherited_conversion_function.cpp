// A conversion function is inherited ([class.conv.fct]): user conversions
// looked only at the class's own members (gcc bitmap_view<T> to const_bitmap
// through base_bitmap_view's operator, IOR_REG_SET_HRS in loop-iv, lra-remat,
// sched-deps, sel-sched-ir).
#include <stdio.h>
struct bitmap_head { int n; };
typedef const bitmap_head *const_bitmap;
typedef bitmap_head *bitmap;
struct hrs { unsigned long e[2]; };
template <typename T> struct array_traits;
template <> struct array_traits<hrs> {
  typedef unsigned long element_type;
  static const bool has_constant_size = true;
  static const unsigned constant_size = 2;
};
template <typename T, typename Traits = array_traits<T>, bool has_constant_size = Traits::has_constant_size>
class bitmap_view;
template <typename T, typename Traits = array_traits<T> >
class base_bitmap_view {
public:
  typedef typename Traits::element_type array_element_type;
  base_bitmap_view (const T &a, int *) { m_head.n = (int) a.e[0]; }
  operator const_bitmap () const { return &m_head; }
private:
  base_bitmap_view (const base_bitmap_view &);
  bitmap_head m_head;
};
template <typename T, typename Traits>
class bitmap_view<T, Traits, true> : public base_bitmap_view<T, Traits> {
public:
  bitmap_view (const T &array) : base_bitmap_view<T, Traits> (array, m_els) {}
private:
  int m_els[Traits::constant_size];
};
static int bitmap_ior_into (bitmap a, const_bitmap b) { a->n += b->n; return a->n; }
struct A0 { int pad = 9; };
struct B { int v = 3; operator const int * () const { return &v; } };
struct D : A0, B { };
static int f (const int *p) { return *p; }
int main () {
  bitmap_head h { 1 };
  hrs r { { 41, 0 } };
  D d; const int *q = d;
  printf ("%d %d %d %d\n", f (d), *q, d ? 1 : 0, bitmap_ior_into (&h, bitmap_view<hrs> (r)));
}
