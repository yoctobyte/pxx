/* the type of an enum (unsigned int, int with a negative value, 64-bit when
   needed), sizeof of expressions starting with `*` or a statement expression,
   and what _Generic sees */
#include <stdio.h>
enum en { A, B, C };
enum neg { M = -1, N };
typedef enum { X, Y } te;
typedef enum tagged { P0, P1 } tagged_t;
enum big { Z = 0x80000000u };
enum wide { W = 0x100000000LL, W2 };
enum wneg { V = -0x100000000LL, V2 = 5 };
enum later;
struct s { enum en m; te t; enum neg n; enum en bf : 2; enum neg nb : 2; enum { IN0, IN1 } in; };
static enum en f (void) { return A; }
static int take (enum en e) { return e - 1 < 0; }
static int peek (enum later *p);
enum later { L0, L1 };
static int peek (enum later *p) { return *p - 1 < 0; }
extern int proto (unsigned int);
int proto (enum en e) { return e > 5; }

#define T(x) _Generic ((x), _Bool: "bool", char: "char", int: "int", unsigned: "uint", long: "long", \
  unsigned long: "ulong", long long: "llong", unsigned long long: "ullong", float: "float", double: "double", \
  long double: "ldouble", int *: "int*", long long *: "llong*", _Bool *: "bool*", void *: "void*", default: "other")

long long gll; unsigned long long gull; _Bool gb; int ga[4], *gp = ga + 1; char gc = 1;

int main (void)
{
  enum en e = A; enum neg n = N; te t = X; tagged_t tt = P0; struct s s = { A, X, M, C, M, IN0 };
  enum en a[2] = { A, B }, *p = a; enum later l = L0;
  volatile int m = -1;
  printf ("%d %d %d %d %d %d %d %d %d\n", e - 1 < 0, n - 1 < 0, t - 1 < 0, tt - 1 < 0, s.m - 1 < 0, s.t - 1 < 0,
          s.n < 0, a[0] - 1 < 0, *p - 1 < 0);
  printf ("%d %d %d %d %d %d %d\n", e > m, m < t, f () > m, A - 1 < 0, (enum en) 0 > m, take (e), peek (&l));
  printf ("%d %d %d %d\n", s.bf == C, s.nb == M, s.in - 1 < 0, proto (m));
  printf ("%lld %lld %lld\n", (long long) (e - 1), (long long) -t, (long long) (n - 2));
  e = m; printf ("%d %lld %d %g\n", e, (long long) e, e < 0, (double) e);
  e = 0; e--; printf ("%d %d %d\n", e > 5, e / 2 > 0, (int) (e >> 31));
  for (n = N; n >= M; n--) printf ("n %d\n", n);
  switch (e) { case A: printf ("A\n"); break; case -1u: printf ("max\n"); break; default: printf ("default\n"); }
  printf ("%d %d %d %d %d %d\n", (int) sizeof (enum en), (int) sizeof (enum neg), (int) sizeof (enum big), (int) sizeof (enum wide),
          (int) sizeof (enum wneg), (int) sizeof (te));
  { enum big z = Z; enum wide w = W2; enum wneg v = V;
    printf ("%lld %lld %lld %d\n", (long long) z, (long long) w, (long long) v, w - W2 - 1 < 0); }
  { enum en { Q = -5 }; enum en q = Q; printf ("inner %d\n", q - 1 < 0); { enum en { R = 7 }; enum en r = 0; printf ("inner %d\n", r - 1 < 0); }
    q = Q; printf ("inner %d\n", q < 0); }
  { enum en q = A; printf ("outer %d\n", q - 1 < 0); }

  /* sizeof */
  printf ("%d %d %d %d\n", (int) sizeof (*gp ? *gp : 0L), (int) sizeof (*gp ^ 1LL), (int) sizeof (*gp + 1.0), (int) sizeof (*gp * gull));
  printf ("%d %d %d %d\n", (int) sizeof (*gp), (int) sizeof (*(gp + 1)), (int) sizeof (*&ga), (int) sizeof (*gp++));
  printf ("%d %d %d\n", (int) sizeof (({ gc; })), (int) sizeof ({ long k = 1; k; }), (int) sizeof (1 + ({ gc; })));
  printf ("%d %d %d %d\n", (int) sizeof (gb++), (int) sizeof (gb--), (int) sizeof (++gb), (int) sizeof (gb + 0));
  gb = 0; printf ("%d", gb++); printf ("%d", gb++); printf ("%d", gb--); printf ("%d", gb--); printf ("%d\n", gb);

  /* _Generic */
  printf ("%s %s %s %s %s\n", T (e), T (n), T (A), T (t), T (e + 1));
  printf ("%s %s %s %s %s\n", T (gp++), T (--gp), T (gp += 1), T (gp = ga), T ((0, gp)));
  printf ("%s %s %s %s %s\n", T (gll), T (gull), T (-gll), T (gll++), T (1 ? gll : 0));
  printf ("%s %s %s %s %s %s\n", T (1.0L), T (gb++), T (&gb), T ((void *) 0), T (&gll), T (gc ? 1 : 2.0));
  return 0;
}
