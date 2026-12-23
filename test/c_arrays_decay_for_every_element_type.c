/* An array name is an address in an expression, whatever its elements are:
   `x + i` of a float array is no float addition, and `c ? u : p` of an
   unsigned array no unsigned value. */
#include <stdio.h>
#define TYPES(M) M(schar, signed char) M(uchar, unsigned char) M(sh, short) M(ush, unsigned short) M(in, int) M(un, unsigned) \
  M(lo, long) M(ul, unsigned long) M(bo, _Bool) M(fl, float) M(db, double) M(ld, long double)
#define ONE(N, T) \
static T g_##N[6] = { 1, 0, 1, 1, 0, 1 }, m_##N[3][4] = { { 1, 0, 1, 0 }, { 0, 1, 1, 0 }, { 1, 1, 0, 1 } }; \
struct s_##N { int k; T a[5]; }; static struct s_##N sg_##N = { 7, { 0, 1, 1, 0, 1 } }; \
static T first_##N (const T *p) { return *p; } \
static void t_##N (int i, long j, unsigned u, int c) \
{ \
  T l[6] = { 1, 1, 0, 1, 0, 1 }, *p = l, *q; struct s_##N *sp = &sg_##N; int n = 0; long d; \
  n = n * 2 + (first_##N (g_##N + i) != 0); n = n * 2 + (*(g_##N + j) != 0); n = n * 2 + (*(u + l) != 0); \
  n = n * 2 + (*(l + 5 - i) != 0); n = n * 2 + (first_##N (sg_##N.a + i) != 0); n = n * 2 + (*(sp->a + j) != 0); \
  n = n * 2 + (*(m_##N[i] + j) != 0); n = n * 2 + (*(*(m_##N + i) + u) != 0); n = n * 2 + ((g_##N + 2)[i] != 0); \
  q = c ? g_##N : p; n = n * 2 + (q == g_##N); q = c ? p : g_##N; n = n * 2 + (q == l); q = !c ? g_##N : p; n = n * 2 + (q == p); \
  q = c ? g_##N : 0; n = n * 2 + (q == &g_##N[0]); q = !c ? 0 : l; n = n * 2 + (q == p); q = c ? sp->a : g_##N; n = n * 2 + (q == sg_##N.a); \
  q = c ? m_##N[i] : p; n = n * 2 + (q == &m_##N[i][0]); \
  n = n * 2 + (g_##N + i > g_##N); n = n * 2 + (l + i == &l[i]); n = n * 2 + (g_##N != 0); n = n * 2 + !g_##N; n = n * 2 + (_Bool) l; \
  d = (g_##N + 4) - g_##N; n = n * 2 + (d == 4); d = &l[5] - l; n = n * 2 + (d == 5); q = l; q += i; n = n * 2 + (q - l == i); \
  q = (g_##N, l) + i; n = n * 2 + (q == l + i); \
  printf ("%s %d %d\n", #N, n, (int) (sizeof (g_##N + i) + sizeof (c ? g_##N : l))); \
}
TYPES (ONE)
#define CALL(N, T) t_##N (2, 3, 1, 1);
int main (void) { TYPES (CALL) return 0; }
