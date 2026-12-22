/* C90 implicit int: functions, parameters, objects, locals; -std=c89 and gnu89.
   feature-c-std-c89-and-gnu89 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int num;
typedef struct s { int a; } S, *SP;
struct s mk (v) { struct s r; r.a = v; return r; }
struct t { int z; } tv, *tp;
num tdvar;
static cnt = 7, arr[3] = { 1, 2, 3 };
extern ext ();
static *sp;
const lim = 12;
gv;
gi = 5;
S (*fp) () = mk;
num (paren) (num a) { return a + 1; }
add (a, b) { return a + b; }
sub (a, b) int a, b; { return a - b; }
main ()
{
  register i, sum = 0;
  auto loc = 9;
  static st = 4;
  const c = 2;
  num n = 3;
  SP p = malloc (sizeof (S));
  p->a = 6;
  sp = &cnt;
  for (i = 0; i < 3; i++) sum += arr[i];
  { struct { int q; } l; l.q = 1; sum += l.q; }
  tv.z = 8; tp = &tv; tdvar = 1;
  printf ("%d %d %d %d %d %d %d\n", sum, loc, st, c, n, p->a, *sp);
  printf ("%d %d %d %d %d %d %d %d\n", lim, gv, gi, fp (11).a, paren (1), add (2, 3), sub (9, 4), tp->z + tdvar);
  printf ("%d %d\n", (int) strlen ("abc"), ext (3));
  return 0;
}
ext (x) { return x * 100; }
