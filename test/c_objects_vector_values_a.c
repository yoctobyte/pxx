/* c_objects_vector_values_a.c calls, _b.c defines; tools/c_objects_cross.sh links them */
#include "c_objects_vector_values.h"
static int four(double d) { d += d; d += d; return (int)d; }
static void pf(const char *n, v4f v) { printf("%s %d %d %d %d\n", n, four(v[0]), four(v[1]), four(v[2]), four(v[3])); }
static void pi(const char *n, v4i v) { printf("%s %d %d %d %d\n", n, v[0], v[1], v[2], v[3]); }
int main(void)
{
  v4f a = {1.5f, 2.5f, 3.5f, 4.5f}; v2f b = {5.25f, 6.25f}; v4i i = {1, 2, 3, 4}, j = {10, 20, 30, 40}; v8c c = {1, 2, 3, 4, 5, 6, 7, 8};
  v4f (*volatile p1)(int, v4f, int, v2f) = f1; struct V2 (*volatile p2)(int, struct V2, struct V2) = g2;
  struct V1 v1 = {{1, 2, 3, 4}}; struct V2 v2 = {{1, 2, 3, 4}, {5, 6, 7, 8}}; struct V4 v4 = {{{1, 2, 3, 4}, {5, 6, 7, 8}, {9, 10, 11, 12}, {13, 14, 15, 16}}};
  struct W3 w = {{1, 2}, {1, 2, 3, 4, 5, 6, 7, 8}, {3, 4}}; struct M m = {{1, 2, 3, 4}, 9}; struct Q q = {{1, 2}, 3.5};
  struct S6 s6 = {{1, 2, 3, 4}, 500}; struct S7 s7 = {{1, 2, 3, 4, 5, 6, 7}}; struct S11 s11 = {{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}};
  a = f1(1, a, 2, b); pf("f1", a); a = p1(3, a, 4, b); pf("p1", a);
  b = f2(b, c); printf("f2 %d %d\n", four(b[0]), four(b[1])); i = f3(i, 7.5, j); pi("f3", i);
  v1 = g1(v1); pf("g1", v1.a); v2 = g2(3, v2, v2); pf("g2", v2.a); pi("g2", v2.b); v2 = p2(4, v2, g2(1, v2, v2)); pf("p2", v2.a); pi("p2", v2.b);
  v4 = g4(v4, v4, v4); pi("g4", v4.a[0]); pi("g4", v4.a[3]);
  w = g3(w, 2.5f, w); printf("g3 %d %d %d %d %d %d\n", four(w.a[0]), four(w.a[1]), w.b[0], w.b[7], four(w.c[0]), four(w.c[1]));
  m = gm(m, m); pf("gm", m.a); printf("gm %d\n", m.n); q = gq(q, q); printf("gq %d %d %d\n", four(q.a[0]), four(q.a[1]), four(q.d));
  printf("many %d\n", many(1, i, j, i, j, i, j, i, j, 2, j, b, i));
  printf("va %d %d\n", va(1, i, 5, v2, c, s7), va(4, i, 5, v2, c, s7, j, 6, v2, c, s7, i, 7, v2, c, s7, j, 8, v2, c, s7));
  printf("odd %d\n", odd(1, 2, 3, 4, 5, 6, 7, 8, s6, s7, s11, s6));
  return 0;
}
