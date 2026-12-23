#include <cstdio>
// a constructor written `= default` in constant evaluation: each base and
// member by default (the compiler recursed until it crashed)
template <long N> struct I { static constexpr long v = N; };
struct S { int a = 4; S () = default; constexpr S (int x) : a (x) {} };
struct T { S s; int b = 3; T () = default; };
struct U : S { int c = 9; constexpr U () : S () {} };
constexpr S s; constexpr T t; constexpr int f () { S x; T y; U u; y.s.a = 7; return x.a * 1000 + y.s.a * 100 + y.b * 10 + u.c + u.a; }
int main () { printf ("%ld %ld %ld\n", I<s.a>::v, I<t.s.a + t.b>::v, I<f ()>::v); }
