// equal to g++: a class nested in a class template, named outside through a
// concrete specialization (gsi<int>::array_type), is the instance's own
// class, so the instance's members taking it take it (gcc rtl-iter.h's
// subrtx_iterator::array_type)
#include <stdio.h>
struct vl_embed { };
struct vl_ptr { };
struct va_heap { typedef vl_ptr default_layout; };
template<typename, typename, typename> struct vec;
template<typename T, typename A = va_heap, typename L = typename A::default_layout>
struct vec { };
template<typename T, typename A>
struct vec<T, A, vl_embed>
{
  T *address (void) { return m_vecdata; }
  T m_vecdata[4];
};
template <typename T>
class gsi
{
public:
  typedef typename T::value_type value_type;
  class array_type
  {
  public:
    array_type () : heap (0) { }
    value_type stack[4];
    vec <value_type, va_heap, vl_embed> *heap;
  };
  gsi (array_type &a) : m_array (a), m_base (0) { }
  void next ();
  array_type &m_array;
  value_type *m_base;
};
template <typename T>
inline void gsi <T>::next ()
{
  if (m_array.heap)
    m_base = m_array.heap->address ();
}
struct acc { typedef int value_type; };
typedef gsi <acc> it;
template <typename T>
class gsi2
{
public:
  class array_type { public: int stack[4]; };
  static int sget (array_type a) { return a.stack[0]; }
};
static int f8 ()
{
  gsi2 <int>::array_type a; a.stack[0] = 5;
  printf ("%d\n", gsi2 <int>::sget (a));
  return 1;
}
int main ()
{
  it::array_type arr;
  vec <int, va_heap, vl_embed> v; v.m_vecdata[0] = 42;
  arr.heap = &v;
  it i (arr);
  i.next ();
  f8 ();
  printf ("%d\n", *i.m_base);
  return 0;
}
