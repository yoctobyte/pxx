// Inside a class template, a base's injected class name reached through
// the class's own name: `typename FlatTuple::FlatTupleBase::Indices` and
// the mem-initializer `FlatTuple::FlatTupleBase (...)` (googletest's
// FlatTuple, gtest-internal.h). The template's bare name stands for the
// base specialization. Both failed: "`FlatTupleBase` is not a namespace
// or class" and "expected a member or base to initialize".
#include <stdio.h>
#include <stddef.h>

template <size_t... I> struct IS {};
template <size_t N, typename I, typename... T> struct EFL;
template <size_t N, size_t... I, typename... T> struct EFL<N, IS<I...>, T...> { typedef int type; };

template <typename D, typename I> struct Base {
  using Indices = I;
  Base () = default;
  explicit Base (int x) : v (x) {}
  int v = 0;
};

template <typename... T>
class FT : private Base<FT<T...>, IS<0, 1>> {
  using Indices = typename FT::Base::Indices;
 public:
  FT () = default;
  explicit FT (int x) : FT::Base (x) {}
  int get () const { return this->v; }
  template <size_t K> typename EFL<K, Indices, T...>::type twice () const { return 2 * this->v; }
};

int main ()
{
  FT<int, char> a (5), b;
  printf ("%d %d %d\n", a.get (), a.twice<0> (), b.get ());
  return 0;
}
