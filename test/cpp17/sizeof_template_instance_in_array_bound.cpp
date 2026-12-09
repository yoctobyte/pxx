// sizeof of a class template instance in a class template's array bound,
// gcc's auto_vec<poly_int64, 32>: \x60unsigned char m_data[sizeof (T) * N]\x60
// with T = poly_int<1, long>. The size came from an unresolved template-id
// (no layout: the bound failed to fold, then \x60N\x60 was not declared, or
// it was 1).
#include <stdio.h>
#include <stddef.h>

template <unsigned N, typename C> struct poly_int { C coeffs[N]; };
typedef poly_int<1, long> poly_int64;

template <typename T, size_t N = 0> class auto_vec;
template <typename T, size_t N> class auto_vec {
public:
  int cap() const { return (int)N; }
  unsigned char m_data[sizeof(T) * N];
};
template <typename T> class auto_vec<T, 0> {};

template <typename T, typename Shape, typename Derived>
class vector_builder : public auto_vec<T, 32> { public: Shape s; };
template <typename T>
class int_vector_builder : public vector_builder<T, poly_int64, int_vector_builder<T> > {};

template <class C> struct P { C c; };
template <class T> struct A { char d[sizeof(T)]; };
template <class T, int N> struct B { char d[N * sizeof(T)]; };

int main() {
  int_vector_builder<poly_int64> v;
  A<P<long> > a;
  B<P<long>, 2> b;
  printf("%d %d %d %d\n", (int)sizeof v.m_data, v.cap(), (int)sizeof a.d, (int)sizeof b.d);
  return 0;
}
