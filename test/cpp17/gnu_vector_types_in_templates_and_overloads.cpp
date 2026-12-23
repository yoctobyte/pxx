// overloads, mangling, exceptions, conversions, partial specialisation
#include <cstdio>
#include <vector>
#include <utility>
#include <typeinfo>
typedef int v4si __attribute__ ((vector_size (16)));
typedef unsigned v4su __attribute__ ((vector_size (16)));
typedef double v2df __attribute__ ((vector_size (16)));
typedef float v2sf __attribute__ ((vector_size (8)));
typedef char v32qi __attribute__ ((vector_size (32)));
template <typename T> struct name { static const char *get () { return "other"; } };
template <> struct name<v4si> { static const char *get () { return "v4si"; } };
template <typename T> struct name<T *> { static const char *get () { return "ptr"; } };
template <typename T, int N> struct simd { typedef T vt __attribute__ ((vector_size (16))); };
int f (v4si) { return 1; } int f (v4su) { return 2; } int f (v2df) { return 3; } int f (const v2sf &) { return 4; } int f (v32qi *) { return 5; }
template <typename T> int g (T) { return 0; } template <typename T> int g (T *) { return 1; }
struct W { v2df d; operator v2df () const { return d; } W (v2df x) : d (x) {} W &operator+= (W o) { d += o.d; return *this; } };
struct M { W a, b; char c; };
v4si thrower (int k) { if (k) throw v4si { k, k + 1, k + 2, k + 3 }; return v4si { }; }
int main ()
{
  v4si a = { 1, 2, 3, 4 }; v4su u = (v4su) a; v2df d = { 1.5, 2.5 }; v2sf s = { 1, 2 }; v32qi q = { 'a' };
  printf ("%d%d%d%d%d %d%d\n", f (a), f (u), f (d), f (s), f (&q), g (a), g (&a));
  printf ("%s %s %s\n", name<v4si>::get (), name<v4si *>::get (), name<v4su>::get ());
  printf ("%s\n", name<simd<int, 4>::vt>::get ());
  printf ("%s %s %s %s\n", typeid (v4su).name (), typeid (v2df).name (), typeid (v2sf *).name (), typeid (int (*) (v32qi)).name ());
  W w (d); w += w; v2df r = w; printf ("%g %g\n", r[0], r[1]);
  M m { d, w, 'x' }; M n = m; printf ("%g %g %c %zu\n", n.a.d[1], n.b.d[0], n.c, sizeof (M));
  try { thrower (5); } catch (const v4si &e) { printf ("%d %d\n", e[0], e[3]); }
  std::vector<v4si> v; for (int i = 0; i < 40; i++) v.push_back (a * i); v4si t = {}; for (auto &x : v) t += x; printf ("%d %d\n", t[0], t[3]);
  std::pair<int, v2df> p (3, d); auto p2 = p; printf ("%d %g\n", p2.first, p2.second[0]);
  std::swap (a, t); printf ("%d %d\n", a[1], t[1]);
  v4si c = a; c ^= t; c |= 1; c &= ~t; c <<= 1; c %= 7; printf ("%d %d %d %d\n", c[0], c[1], c[2], c[3]);
  v4si mask = (a > t) & (a < 3000); printf ("%d %d\n", mask[0], mask[3]);
  const v4si &cr = a; printf ("%d %d\n", cr[2], (cr + t)[2]); static v4si st[3]; st[1] = a; printf ("%d %d\n", st[1][1], st[2][1]);
  long total = 0; for (int i = 0; i < 4; i++) total += a[i] * (long) t[i]; printf ("%ld\n", total);
  return 0;
}
