// gcc's poly_int64 from an int (build_int_cst (type, 0)), three gaps:
// - a converting constructor template (`template<typename ...Cs>
//   poly_int (const Cs &...)`) was never an implicit conversion: "no
//   viable function";
// - `>=` inside a template argument list closed the list
//   (`poly_int_fullness<sizeof... (Cs) >= N>`);
// - a delegating constructor (`: poly_int (..., cs...)`) compiled and
//   skipped its target: the object stayed uninitialized (any class, any
//   delegating constructor).
#include <stdio.h>

struct full {};
struct hungry {};
template <bool> struct fullness;
template <> struct fullness<false> { using type = hungry; };
template <> struct fullness<true> { using type = full; };

template <unsigned N, typename C> struct poly_int {
  C coeffs[N];
  poly_int() = default;
  template <typename... Cs> constexpr poly_int(const Cs &... cs)
      : poly_int(typename fullness<sizeof...(Cs) >= N>::type(), cs...) {}
  template <typename... Cs> constexpr poly_int(full, const Cs &... cs) : coeffs{(C)cs...} {}
  template <typename C0, typename... Cs> constexpr poly_int(hungry, const C0 &c0, const Cs &... cs)
      : poly_int(c0, cs..., (C)0) {}
};
typedef poly_int<1, long> poly_int64;
typedef poly_int<2, long> poly_int2;

static long build_int_cst(int type, poly_int64 v) { return type * 100 + v.coeffs[0]; }
static long two(poly_int2 v) { return v.coeffs[0] * 10 + v.coeffs[1]; }

struct S { long c; template <typename T> S(const T &x) : c((long)x * 2) {} };
static long take(S s) { return s.c; }

struct D {
  int v;
  D(int a, int b) : v(a + b) {}
  D(int a) : D(a, 1) {}
  template <class T> D(T a, T b) : D((int)a, (int)b + 2) {}
};

template <int N> int ge() { return sizeof(typename fullness<N >= 2>::type) + N; }

int main() {
  D d1(5), d2(5L, 3L);
  printf("%ld %ld %ld %ld\n", build_int_cst(3, 0), build_int_cst(1, 41), two(7), take(21));
  printf("%d %d %d %d\n", d1.v, d2.v, ge<1>(), ge<3>());
  return 0;
}
