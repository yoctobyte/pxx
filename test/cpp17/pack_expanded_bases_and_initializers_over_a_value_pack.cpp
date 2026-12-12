// A base-specifier and a mem-initializer expanded over a pack of values
// (`struct TB : EB<I>... { TB (int x) : EB<I> (x)... {} }`; googletest's
// FlatTupleBase : FlatTupleElemBase<FlatTuple<T...>, Idx>...). Three gaps:
// the in-class body skipper took `(x)... {` for more initializers and ran
// to the end of the file ("unterminated class"); the parser dropped the
// `...` after a mem-initializer; and the base pack's length was not found
// for a non-type pack, so the instance kept one bogus base and the
// destructor check recursed without end.
#include <stdio.h>
#include <utility>

template <int I> struct EB { int value; explicit EB (int v) : value (v + I) {} };
template <int... I> struct TB : EB<I>... {
  explicit TB (int x) : EB<I> (x)... {}
  int sum () const { return (static_cast<const EB<I> &> (*this).value + ...); }
};

template <size_t... I> struct IS {};
template <typename D, size_t I> struct Elem { int value; explicit Elem (int v) : value (v) {} Elem () = default; };
template <typename D, typename Idx> struct Tb;
template <typename... T> struct Tup;
template <size_t... Idx, typename... T>
struct Tb<Tup<T...>, IS<Idx...>> : Elem<Tup<T...>, Idx>... {
  Tb () = default;
  explicit Tb (T... t) : Elem<Tup<T...>, Idx> (std::move (t))... {}
};

int main ()
{
  TB<1, 2, 3> b (10);
  Tb<Tup<int, int>, IS<0, 1>> t (3, 4);
  printf ("%d %d %d\n", b.sum (), static_cast<Elem<Tup<int, int>, 0> &> (t).value,
          static_cast<Elem<Tup<int, int>, 1> &> (t).value);
  return 0;
}
