#include <cstdio>
#include <string>
// a default member initializer reading members of the aggregate being made
template <long N> struct I { static constexpr long v = N; };
struct A { int n = 5; int m { n + 1 }; constexpr int s () const { return n * 10 + m; } };
struct B { std::string a = "ab"; std::string b = a + "!"; size_t n = b.size (); const B *self = this; };
struct C { int k; A a { k }; int t = a.m * 2; int u[2] = { t, k }; };
struct D : A { int z = n + m; };
template <class T> struct E { T x; T y = twice (); constexpr T twice () const { return x * 2; } };
struct F { int q = 3; A mk () { return A { this->q }; } A mk2 () { return { q + 1 }; } C c () { return C { q }; } };
A g { 8 }; static E<long> h { 21 };
constexpr A ca { 7 }; constexpr int fa () { A a {}; C c { 2 }; return a.s () * 1000 + c.t * 10 + c.u[1]; }
void take (const C &c) { printf ("%d %d %d %d\n", c.a.m, c.t, c.u[0], c.u[1]); }
int main () {
  A a { 7 }, b {}, *p = new A { 9 };
  printf ("%d %d %d %d %ld\n", a.m, b.m, p->m, g.m, h.y);
  B s { "xyz" }; printf ("%s %s %zu %d\n", s.a.c_str (), s.b.c_str (), s.n, s.self == &s);
  take ({ 4 }); take (C { 5, { 1 } });
  D d { { 3 } }; printf ("%d\n", d.z);
  F f; printf ("%d %d %d %d\n", f.mk ().m, f.mk2 ().m, f.c ().t, E<int> { f.q }.y);
  A arr[3] = { { 1 }, {}, { 3 } }; printf ("%d %d %d\n", arr[0].m, arr[1].m, arr[2].m);
  printf ("%ld %ld\n", I<ca.s ()>::v, I<fa ()>::v);
}
