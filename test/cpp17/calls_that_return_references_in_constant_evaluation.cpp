#include <cstdio>
#include <array>
#include <tuple>
#include <utility>
#include <algorithm>
// functions returning references used as places, and what they need: arrays in
// classes with no constructor, bit-field stores, conditional lvalues
template <long N> struct I { static constexpr long v = N; };
struct Q { int a; char c; };
template <class T, int N> struct V { T d[N] {}; int n = 0; constexpr void push (const T &x) { d[n++] = x; } constexpr T &operator[] (int i) { return d[i]; } constexpr T *begin () { return d; } constexpr T *end () { return d + n; } constexpr V &add (const T &x) { push (x); return *this; } };
constexpr int f1 () { V<int, 4> v; v.push (3); v[0] += 4; ++v[1]; v[1]++; v[2]--; return v.d[0] * 100 + v.d[1] * 10 + v.n + v.d[2]; }
constexpr int f2 () { V<Q, 4> v; v.push ({ 3, 4 }); v.push (Q { 5, 6 }); v[0].a = 8; int s = 0; for (auto &q : v) { q.c++; s = s * 100 + q.a * 10 + q.c; } return s; }
constexpr int f3 () { V<int, 4> v; v.add (1).add (2).add (3); int &r = v[1]; r = 9; int s = 0; for (int x : v) s = s * 10 + x; return s; }
constexpr int f4 () { std::array<int, 5> a = { 5, 3, 1, 4, 2 }; a[2] = 9; a.front () = 7; int s = 0; for (int x : a) s = s * 10 + x; return s; }
constexpr int f5 () { std::tuple<int, long, char> t (1, 2, 3); std::get<1> (t) = 40; return std::get<0> (t) + std::get<1> (t) + std::get<2> (t); }
constexpr int f6 () { int a = 3, b = 9; (a < b ? a : b) = 5; return std::max (a, b) * 100 + std::min (a, b) * 10 + std::clamp (12, 0, 7); }
constexpr int &nx (int &c) { ++c; return c; }
constexpr int f7 () { int c = 0; nx (c) += 10; int &r = nx (c); r *= 2; double d[2] = { 1.5, 2 }; int i = 0; d[i++] *= 4; return c * 100 + i * 10 + (int) d[0]; }
struct B { unsigned a : 3; int b : 5; }; constexpr int f8 () { B x {}; x.a = 9; x.b = 17; x.a += 8; return x.a * 100 + x.b; }
constexpr auto mk () { std::array<unsigned char, 16> t {}; for (int i = 0; i < 16; ++i) t[i] = i * 17; return t; } constexpr auto T = mk ();
// a class template's default member initializers, with and without a constructor
template <class T> struct A { T n = 5; T m { 6 }; constexpr T s () const { return n * 10 + m; } };
template <class T> struct C { T n = 5; T a[3] = { 1, 2, 3 }; T k; constexpr C (T x) : k (x) {} constexpr T s () const { return n * 100 + a[1] * 10 + k; } };
constexpr int f9 () { A<int> a; A<int> b { 7 }; return a.s () * 100 + b.s (); }
constexpr int f10 () { C<int> c (4); return c.s (); }
// a shift into the sign bit, as an enumerator (gcc's INTTYPE_MINIMUM)
#define MIN(t) ((t) ((t) 1 << (sizeof (t) * 8 - 1)))
enum memmodel { LAST = 6, MODEL_MIN = MIN (int), MODEL_MAX = ~0 - MIN (int) };
int main () {
  printf ("%d %d\n", MODEL_MIN, MODEL_MAX);
  printf ("%ld %ld\n", I<f9 ()>::v, I<f10 ()>::v);
  printf ("%ld %ld %ld %ld\n", I<f1 ()>::v, I<f2 ()>::v, I<f3 ()>::v, I<f4 ()>::v);
  printf ("%ld %ld %ld %ld\n", I<f5 ()>::v, I<f6 ()>::v, I<f7 ()>::v, I<f8 ()>::v);
  printf ("%ld %d\n", I<T[5]>::v, T[7]);
}
