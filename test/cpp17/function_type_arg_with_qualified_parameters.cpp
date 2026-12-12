// A function type whose first parameter starts with a qualified name, as a
// template argument (cmake: fn<void(ns::S const&)>, fn<C(ns::S, ns::S)>):
// `( ns::S` read as a parenthesized declarator, so "expected `)`" at the
// `const` or the `,`. A single `int (ns::S)` compiled, as the wrong type.
// Pointers to members (`int (ns::S::*)`) stay nested declarators.
#include <cstdio>
#include <type_traits>

namespace ns { struct S { int v; }; namespace in { struct T { int w; }; } }
template <class F> struct fn { using type = F; };
enum class C { No, Yes };

using A = fn<void (ns::S const &)>::type;
using B = fn<C (ns::S, ns::S)>::type;
using D = fn<int (ns::S)>::type;
using E = fn<int (::ns::in::T const *, ns::S &)>::type;
using P = fn<int (ns::S::*)>::type;
using Q = fn<int (ns::S::*) (ns::S const &)>::type;

int f (ns::S const &s) { return s.v; }
int g (ns::S a, ns::S b) { return a.v + b.v; }

int main () {
  int (*pf) (ns::S const &) = f;
  int (*pg) (ns::S, ns::S) = g;
  ns::S s {3};
  printf ("%d%d%d%d%d%d | %d %d\n",
          (int) std::is_same_v<A, void (const ns::S &)>, (int) std::is_same_v<B, C (ns::S, ns::S)>,
          (int) std::is_same_v<D, int (ns::S)>, (int) std::is_same_v<E, int (const ns::in::T *, ns::S &)>,
          (int) std::is_same_v<P, int ns::S::*>, (int) std::is_member_function_pointer_v<Q>,
          pf (s), pg (s, s));
  return 0;
}
