// SFINAE conditions the way libstdc++ writes them, each equal to g++:
// - a constexpr static member function template called in a template
//   argument (pair's _PCCP::template _ConstructiblePair<U1, U2>())
// - a member template of a class template whose defaults name the class's
//   parameters (template<class U1 = T1, ...> pair(const T1&, const T2&))
// - a base class spelled through an alias template (true_type is
//   __bool_constant<true>), whose value picks a partial specialization
//   (make_unsigned_t, std::__lg)
#include <stdio.h>
#include <type_traits>
#include <bits/stl_algobase.h>

template<bool B, class T = void> struct ei { };
template<class T> struct ei<true, T> { typedef T type; };

struct cp { template<class U> static constexpr bool ok() { return sizeof(U) == 4; } };
template<class U, typename ei<cp::template ok<U>(), bool>::type = true> int f(U) { return 1; }
template<class U, typename ei<!cp::template ok<U>(), bool>::type = false> int f(U) { return 2; }

template<bool C, class A, class B> struct pcc {
  template<class U, class V> static constexpr bool ok() { return C; }
  template<class U, class V> static constexpr bool imp() { return sizeof(U) == sizeof(A); }
};
template<class A, class B> struct pr {
  A a; B b;
  typedef pcc<true, A, B> P;
  template<class U = A, class V = B, typename ei<P::template ok<U, V>() && P::template imp<U, V>(), bool>::type = true>
  constexpr pr(const A& x, const B& y) : a(x), b(y) { }
  template<class U = A, class V = B, typename ei<P::template ok<U, V>() && !P::template imp<U, V>(), bool>::type = false>
  explicit constexpr pr(const A& x, const B& y) : a(x), b(y + 100) { }
};

template<bool v> using bconst = std::integral_constant<bool, v>;
template<class T> struct ih : bconst<false> { };
template<> struct ih<long> : bconst<true> { };
template<class T, bool I = ih<T>::value> struct sel { using type = char; };
template<class T> struct sel<T, true> { using type = long long; };

int main() {
  printf("%d %d\n", f(1), f(1.0));
  pr<int, double> p(1, 2.5);
  printf("%d %.1f\n", p.a, p.b);
  printf("%d %d\n", (int)sizeof(sel<long>::type), (int)sizeof(sel<int>::type));
  long n = 40;
  printf("%d %d\n", (int)std::__lg(n), (int)sizeof(std::make_unsigned_t<short>));
  return 0;
}
