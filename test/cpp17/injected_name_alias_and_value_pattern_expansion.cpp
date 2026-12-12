// googletest's IndexSequence / MakeIndexSequence (gtest-internal.h):
// - `using type = IS;` names the injected class name, the parser's
//   IS-with-no-arguments. `IS<1, 2>::type` (and `M0::type`, inherited
//   from IS<>) took the primary's typedef, never the instance's: a 4-byte
//   non-class, and "member access on a non-class";
// - `IS<I..., (K + I)...>`: an expression pattern expanded over a value
//   pack was not expanded, then its elements had no type (a broken
//   mangled class tag);
// - `typedef typename ::std::vector<T> C;`: `typename` followed by `::`
//   was read as a scope named `typename`.
#include <stdio.h>
#include <stddef.h>
#include <vector>

template <size_t... Is> struct IS { using type = IS; };
template <size_t... I> int cnt (IS<I...>) { return (int) sizeof... (I) * 10 + (int) (0 + ... + I); }

template <bool plus_one, typename T, size_t sizeofT> struct Dbl;
template <size_t... I, size_t sizeofT> struct Dbl<true, IS<I...>, sizeofT> {
  using type = IS<I..., (sizeofT + I)..., 2 * sizeofT>;
};
template <size_t... I, size_t sizeofT> struct Dbl<false, IS<I...>, sizeofT> {
  using type = IS<I..., (sizeofT + I)...>;
};
template <size_t N> struct Make : Dbl<N % 2 == 1, typename Make<N / 2>::type, N / 2>::type {};
template <> struct Make<0> : IS<> {};

struct M0 : IS<> {};
template <int I> struct V1 { using type = V1; char c[I]; };

template <typename T> struct G {
  typedef typename ::std::vector<T> C;
  C c;
  int n () { c.push_back (T ()); c.push_back (T ()); return (int) c.size (); }
};

int main ()
{
  V1<5>::type x;
  x.c[0] = 9;
  M0::type z;
  G<int> g;
  printf ("%d %d %d %d | %d %d %d %d | %d\n", x.c[0], (int) sizeof x, cnt (IS<1, 2>::type ()), cnt (z),
          cnt (Make<2>::type ()), cnt (Make<3>::type ()), cnt (Make<5>::type ()), cnt (Make<0>::type ()), g.n ());
  return 0;
}
