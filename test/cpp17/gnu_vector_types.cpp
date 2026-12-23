#include <cstdio>
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <typeinfo>
typedef int v4si __attribute__ ((vector_size (16)));
typedef float v4sf __attribute__ ((__vector_size__ (16)));
typedef unsigned char v16qi __attribute__ ((vector_size (16), __may_alias__));
typedef long long v2di __attribute__ ((vector_size (2 * sizeof (long long))));
using v8hi __attribute__ ((vector_size (16))) = short;
template <typename T> struct vec4 { typedef T type __attribute__ ((vector_size (16))); type v; T sum () const { T s = 0; for (unsigned i = 0; i < 16 / sizeof (T); i++) s += v[i]; return s; } vec4 operator+ (const vec4 &o) const { return { v + o.v }; } };
template <typename V> V twice (V v) { return v + v; }
template <typename V> auto first (const V &v) { return v[0]; }
void show (const char *n, v4si v) { printf ("%s %d %d %d %d\n", n, v[0], v[1], v[2], v[3]); }
void show (const char *n, v4sf v) { printf ("%s %g %g %g %g\n", n, v[0], v[1], v[2], v[3]); }
struct S { int k; v4si v; S () : k (1), v { 1, 2, 3, 4 } {} v4si &get () { return v; } };
static v4si glob = { 1, 2, 3, 4 };
const v4sf one = { 1, 1, 1, 1 };
v4si __attribute__ ((noinline)) byval (v4si a, const v4si &b, v4si *c) { *c = a - b; return a * b; }
int main ()
{
  v4si a = { 10, 20, 30, 40 }, b { 1, 2 }, c;
  show ("add", a + b); show ("mul", byval (a, glob, &c)); show ("sub", c);
  show ("cmp", a > glob * 10); show ("neg", -a); show ("not", ~a); show ("shl", glob << 3); show ("scal", 100 - a);
  a += glob; a[1] = 7; a[2]++; show ("elt", a); a -= 1; show ("-=1", a);
  show ("flt", one / 4.0f + one); show ("cast", (v4si) (one * 2)); show ("conv", __builtin_convertvector (a, v4sf));
  v4sf f = reinterpret_cast<v4sf> (glob); show ("rein", (v4si) f);
  show ("shuf", __builtin_shuffle (a, (v4si) { 3, 2, 1, 0 })); show ("shuf2", __builtin_shuffle (a, glob, (v4si) { 0, 4, 1, 5 }));
  show ("tw", twice (glob)); show ("tw", twice (one)); printf ("%d %g\n", first (glob), first (one));
  vec4<short> s { { 1, 2, 3, 4, 5, 6, 7, 8 } }; printf ("%d %d\n", (s + s).sum (), (int) sizeof s);
  vec4<double> d { { 1.5, 2.5 } }; printf ("%g\n", (d + d).sum ());
  S o; o.get () += o.v; o.get ()[3] = 0; show ("mem", o.v); printf ("%zu %zu %zu\n", sizeof (S), alignof (S), offsetof (S, v));
  v16qi q; memset (&q, 0x41, 16); v16qi z = q == 0x41; v2di w = (v2di) z; printf ("%llx %d\n", w[0], z[5]);
  v4si arr[2] = { { 1, 2, 3, 4 }, { 5, 6, 7, 8 } }; show ("arr", arr[0] + arr[1]);
  v8hi h = { 1, 2, 3 }; h *= h; printf ("%d %d\n", h[2], (int) sizeof h);
  static_assert (std::is_same<decltype (a == b), v4si>::value, ""); static_assert (std::is_same<decltype (one < one), v4si>::value, ""); static_assert (sizeof (v4si) == 16, "");
  static_assert (std::is_same<decltype (a[0]), int &>::value, ""); static_assert (!std::is_class<v4si>::value, "");
  v4si e = {}; show ("zero", e); show ("tmp", v4si { 1, 2, 3, 4 } + v4si ()); auto l = [&] (v4si x) { return x + a; }; show ("lam", l (glob));
  v4si *p = new v4si (glob); show ("new", *p); delete p; int i = 2; printf ("%d %s\n", (*&a)[i], typeid (v4si).name ());
  return 0;
}
