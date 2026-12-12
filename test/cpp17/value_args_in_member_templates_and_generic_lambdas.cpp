// Value template arguments over a template's own parameters, in the bodies
// the parser reads late or without a template head of their own:
//  - a member template defined inside a plain class (its body is parsed
//    once the class is complete, and was parsed at template depth 0);
//  - a generic lambda (its operator() is a template; its body was parsed
//    at the enclosing depth);
//  - a constexpr local initialized from an integral_constant parameter
//    whose type is a template parameter (`constexpr size_t j = idx;`, as
//    std::variant's copy-assignment visitor writes it).
// pxx took `I::value` and `j` for concrete there: every instance chose the
// same T2 (or the primary), silently.
#include <cstdio>
#include <type_traits>

template <unsigned long N> struct T2 { using type = int; };
template <> struct T2<1> { using type = double; };
template <> struct T2<2> { using type = char; };

using z = std::integral_constant<unsigned long, 0>;
using o = std::integral_constant<unsigned long, 1>;
using t = std::integral_constant<unsigned long, 2>;

struct A {
  template <class I> int direct (I) { return sizeof (typename T2<I::value>::type); }
  template <class I> int alias (I) { using Tj = typename T2<I::value>::type; return sizeof (Tj); }
  template <class I> int local (I idx) { constexpr unsigned long j = idx; using Tj = typename T2<j>::type; return sizeof (Tj); }
};
struct B { template <class I> int out (I); };
template <class I> int B::out (I) { return sizeof (typename T2<I::value>::type); }
template <class Q> struct C { template <class I> int in (I) { return sizeof (typename T2<I::value>::type); } };

template <class I> int fn (I idx) { constexpr unsigned long j = idx; return sizeof (typename T2<j>::type); }

auto la = [] (auto idx) { constexpr unsigned long j = idx; using Tj = typename T2<j>::type; return (int) sizeof (Tj); };
auto lb = [] (auto idx) {
  constexpr unsigned long j = idx;
  using Tj = typename T2<j>::type;
  if constexpr (std::is_same_v<Tj, int>) return 1; else return 2;
};

int main () {
  A a; B b; C<int> c;
  printf ("%d%d%d %d%d%d %d%d%d | %d%d %d%d | %d%d%d | %d%d%d %d%d\n",
          a.direct (z ()), a.direct (o ()), a.direct (t ()),
          a.alias (z ()), a.alias (o ()), a.alias (t ()),
          a.local (z ()), a.local (o ()), a.local (t ()),
          b.out (z ()), b.out (o ()), c.in (z ()), c.in (o ()),
          fn (z ()), fn (o ()), fn (t ()),
          la (z ()), la (o ()), la (t ()), lb (z ()), lb (o ()));
  return 0;
}
