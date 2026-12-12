// Three pre-existing gaps on std::variant's copy-assignment path:
//  - a function template naming itself, qualified, in its own body
//    (`return ns::a<N - 1> (u);`, libstdc++'s __variant::__get_n<_Np - 3>):
//    the name was not yet in its namespace and `<` read as a comparison,
//    so std::get<3> and up of a variant did not compile;
//  - an explicit template argument `decltype (x) &` / `decltype (x) *`
//    stayed dependent in plain code: no viable callx, and
//    Z<decltype (f) *>::n "a dependent name outside a template";
//  - a [this] generic lambda whose operator() was first analysed for its
//    return type inside decltype (std::__invoke's result) kept its member
//    names bare: `k` undeclared in the C;
//  - a discarded `if constexpr` branch of an instantiated body was still
//    substituted, and its failure (`typename _Nth_type<npos, ...>::type`)
//    failed the whole visitor: `w = v` found no viable std::__invoke;
//  - a constexpr call met in a SFINAE probe looked its unanalysed body's
//    names up from the caller (integral_constant's `return value;`);
//  - decltype(auto) of an xvalue (std::move (x), static_cast<T &&> (x))
//    deduced T, not T&&: variant's move constructor visited a copy and
//    freed it twice.
#include <cstdio>
#include <functional>
#include <string>
#include <variant>

namespace ns {
  template <unsigned long N, class U> constexpr decltype (auto) a (U &&u) {
    if constexpr (N == 0) return u + 0; else return ns::a<N - 1> (u);
  }
  template <unsigned long N, class U> int d (U &&u) {
    if constexpr (N == 0) return u + 1; else return ns::d<N - 1> (u);
  }
}

template <class V> int callx (V &&v) { return v (2); }
template <class V> struct Z { static const int n = sizeof (V); };
struct F { int operator() (int m) { return m + 5; } int pad[3]; };

struct P {
  int k = 0;
  int viaInvoke () { auto l = [this] (auto m) { k = m + 1; }; std::__invoke (l, 2); return k; }
  int viaExplicit () { auto l = [this] (auto m) { k = m + 10; return k; }; return callx<decltype (l) &> (l); }
};

struct S { int a = 1; };
template <class T> decltype (auto) dc (T &&x) {
  if constexpr (std::is_lvalue_reference_v<T>) return static_cast<S &> (x);
  else return static_cast<S &&> (x);
}
decltype (auto) dm (S &x) { return std::move (x); }

int main () {
  F f;
  std::variant<int, char, long, short, double> v (std::in_place_index<4>, 2.5);
  std::variant<int, std::string> s = 5, t = std::string ("xy");
  s = t;
  P p;
  S sx;
  std::variant<int, std::string> u (std::move (t)), m;
  m = std::move (u);
  printf ("%d%d%d | %s %d\n", (int) std::is_same_v<decltype (dc (sx)), S &>,
          (int) std::is_same_v<decltype (dc (std::move (sx))), S &&>, (int) std::is_same_v<decltype (dm (sx)), S &&>,
          std::get<1> (m).c_str (), (int) m.index ());
  printf ("%d %d | %d %d %d | %d %d | %g %d | %s %d\n",
          ns::a<3> (5), ns::d<4> (6),
          callx<decltype (f) &> (f), Z<decltype (f) *>::n, Z<decltype (f) &>::n,
          p.viaInvoke (), p.viaExplicit (),
          std::get<4> (v), (int) v.index (),
          std::get<1> (s).c_str (), (int) s.index ());
  return 0;
}
