/* The declarators after an inline function pointer: their type came from a
   local of the compiler nobody had set, so `pp` was an `int **` in some
   compiles of this file and not in others. */
#include <stdio.h>
static int f(int x) { return x + 1; }
static int g(int x) { return x * 2; }
static int (*pick(int k))(int) { return k ? f : g; }
struct s { int a, b; };
static int deep(int d) { char pad[300]; int i; for (i = 0; i < 300; i++) pad[i] = (char)(d + i); return d ? deep(d - 1) + pad[7] : pad[3]; }
typedef struct s *SP; typedef int *IP; typedef struct s TS;
static int k(void) {
  { SP (*f)(int), x; struct s v = {1,9}; x = &v; printf("I %d\n", x->b); }
  { IP (*f)(int), x, *y; int i = 4; x = &i; y = &x; printf("J %d %d %d\n", *x, **y, (int)sizeof x[0]); }
  { TS *(*f)(TS *, char), x = {3,8}, *y = &x; printf("K %d %d\n", x.b, y->b); }
  { void (*f)(int, char *), *p; int i = 3; p = &i; printf("L %d\n", *(int *)p); }
  { unsigned char (*f)(struct s), u = 255; u++; printf("M %d\n", u); }
  { static struct s (*sf)(int), sw = {2, 6}; static int *(*sg)(int), si = 5; printf("N %d %d\n", sw.b, si); }
  { char *(*f)(int), c = 'q', *t = "str", ca[] = "four"; printf("O %c %s %d\n", c, t, (int)sizeof ca); }
  for (int (*f)(int) = 0, i = 0, *p = &i; i < 2; ++*p) printf("P %d\n", i);
  return 0; }
static int j(void) {
  { char c, ca[] = "four"; printf("1 %d\n", (int)sizeof ca); }
  { char *c, ca[] = "four"; printf("2 %d\n", (int)sizeof ca); }
  { int a, b[] = {1,2,3}; printf("3 %d\n", (int)sizeof b); }
  { char (*f)(int), ca[] = "four"; printf("4 %d\n", (int)sizeof ca); }
  { char *(*f)(int), ca[] = "four"; printf("5 %d\n", (int)sizeof ca); }
  { int (*f)(int), b[] = {1,2,3}, c[2][2] = {{1,2},{3,4}}; printf("6 %d %d %d\n", (int)sizeof b, (int)sizeof c, c[1][0]); }
  { char c, *t = "str", ca[] = "four"; printf("7 %d\n", (int)sizeof ca); }
  { IP a, x; printf("8 %d\n", (int)sizeof x[0]); }
  { IP (*f)(int), x; printf("9 %d\n", (int)sizeof x[0]); }
  { IP (*f)(int), x; printf("10 %d\n", (int)sizeof *x); }
  return 0; }
int main(void)
{
    k(); j();
    int (*fp)(int) = f, ret, *pp, **ppp;
    struct s (*sp)(int), v[2] = { { 1, 2 }, { 3, 4 } }, *q = v;
    int (*(*pk)(int))(int) = pick, n = 5, *pn = &n;
    char (*cp)(void), *c = "abc", d[4];
    long i[3] = { 10, 20, 30 }, (*lf)(long), *l = i;
    pp = &ret; ppp = &pp; ret = fp(40);
    ++*pp; ++**ppp; pp = &n; ++*pp; q++; c++; l++; d[0] = 'z';
    sp = 0; cp = 0; lf = 0;
    printf("%d %d %d %d %s %ld %c\n", ret, n, *pn, q->b, c, *l, d[0]);
    printf("%d %d %d %d\n", pk(1)(10), pk(0)(10), (int)sizeof *pp, sp == 0 && cp == 0 && lf == 0);
    return deep(3) == 0;
}
