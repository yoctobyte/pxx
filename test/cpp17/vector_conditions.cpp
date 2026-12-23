// g++'s vector ?:, !, && and ||: element by element, in templates too
#include <cstdio>
typedef signed char v16qi __attribute__ ((vector_size (16)));
typedef unsigned short v8hu __attribute__ ((vector_size (16)));
typedef int v4si __attribute__ ((vector_size (16)));
typedef unsigned v4su __attribute__ ((vector_size (16)));
typedef long v2di __attribute__ ((vector_size (16)));
typedef float v4sf __attribute__ ((vector_size (16)));
typedef double v2df __attribute__ ((vector_size (16)));
typedef int v8si __attribute__ ((vector_size (32)));

template <class V> void show (const char *n, V v)
{
  printf ("%s:", n);
  for (unsigned i = 0; i < sizeof (V) / sizeof (v[0]); i++) printf (" %g", (double) v[i]);
  printf ("\n");
}
template <class V> V max (V a, V b) { return a > b ? a : b; }
template <class V> V clamp (V v, V lo, V hi) { v = v < lo ? lo : v; return v > hi ? hi : v; }
template <class V> void logic (const char *n, V a, V b)
{
  show (n, !a); show (n, a && b); show (n, a || b); show (n, !(a && b) || a == b);
}
static int calls;
static v4si f (v4si v) { calls++; return v + 1; }

int main ()
{
  v4si a = { 1, 0, -3, 4 }, b = { 0, 0, 7, -1 };
  v4su ua = { 1, 0, 4000000000u, 4 }, ub = { 2, 0, 5, 3000000000u };
  v2di la = { 1L << 40, 0 }, lb = { 5, 1L << 33 };
  v4sf fa = { 1.5f, 0, -2.5f, 8 }, fb = { 1, -0.0f, 3, 9 };
  v2df da = { 1.5, 0 }, db = { -1, 2 };
  v16qi ca, cb; v8hu ha, hb; v8si wa, wb;
  for (int i = 0; i < 16; i++) { ca[i] = i * 37; cb[i] = i % 3 ? 100 - i * 9 : 0; }
  for (int i = 0; i < 8; i++) { ha[i] = i * 9999; hb[i] = i % 2 ? 40000 : 0; wa[i] = i - 3; wb[i] = 3 - i; }
  show ("max", max (a, b)); show ("max", max (ua, ub)); show ("max", max (la, lb));
  show ("max", max (fa, fb)); show ("max", max (da, db)); show ("max", max (ca, cb));
  show ("max", max (ha, hb)); show ("max", max (wa, wb));
  show ("clamp", clamp (a, b - 2, b + 2)); show ("clamp", clamp (fa, fb - 1, fb + 1));
  logic ("si", a, b); logic ("su", ua, ub); logic ("di", la, lb); logic ("qi", ca, cb); logic ("hi", ha, hb);
  logic ("sf", fa, fb); logic ("df", da, db); logic ("w", wa, wb);
  show ("scalar arm", a ? 7 : b); show ("scalar arm", a ? b : 9); show ("scalar arms", a > b ? 1 : 2);
  show ("scalar arms", fa > fb ? 1.5f : -1.0f); show ("mask", a ? fa : fb); show ("long mask", la ? da : db);
  v4si c = a > 0 ? f (a) : f (b);
  show ("both arms", c); printf ("calls %d\n", calls);
  if ((a == a)[0]) show ("nested", a > 0 ? (b > 0 ? a : b) : a - b);
}
