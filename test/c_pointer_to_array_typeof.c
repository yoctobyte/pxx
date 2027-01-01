/* bug-c-pointer-to-array-shapes-that-are-still-lost */
#include <stdio.h>
#define C(a, b) __builtin_types_compatible_p(a, b)
typedef int A4[4]; typedef int (*P4)[4]; typedef int (**PP4)[4]; typedef P4 *PP4b; typedef int A34[3][4]; typedef struct R { int x; double y; } R; typedef R RA[3];
struct S { PP4 a; PP4b b; A34 *c; A34 **d; RA **e; R (**f)[3]; P4 g[2]; const char *(*n)[2]; char *(**nn)[2]; };
int a[4] = {1, 2, 3, 4}, b[2][4] = {{1, 2, 3, 4}, {5, 6, 7, 8}}, c34[2][3][4]; RA ra[2] = {{{1, 2}, {3, 4}, {5, 6}}, {{7, 8}, {9, 10}, {11, 12}}};
const char *nm[2][2] = {{"ab", "cd"}, {"ef", "gh"}};
int main(void) { setvbuf(stdout, 0, _IONBF, 0);
  P4 p = b; PP4 pp = &p; A34 *q = c34; A34 **qq = &q; RA *r = ra; R (**rr)[3] = &r; const char *(*n)[2] = nm; c34[1][2][3] = 77; c34[0][1][2] = 66;
  struct S s = {pp, pp, q, qq, rr, rr, {b, b + 1}, n, (char *(**)[2])&n}, *sp = &s;
  printf("%d %d %d\n", (**s.a)[1], (*s.a)[1][2], (*sp->b)[1][3]);
  printf("%d %d %d %d\n", (*s.c)[1][2], s.c[1][2][3], (**s.d)[1][2], (*s.d)[1][2][3]);
  printf("%d %d %d\n", (int)sizeof **s.d, (int)sizeof (**s.d)[0], (int)sizeof *s.c);
  printf("%d %d %d\n", (**s.e)[1].x, (*s.e)[1][2].x, (int)(*sp->f)[1][0].y);
  printf("%d %d %d %d\n", (*s.g[1])[2], s.g[0][1][3], (int)sizeof *s.g[1], (**sp->b + 1)[0]);
  printf("%d %d\n", (**s.a)[2], (*s.b)[1][1]);
  printf("%s %s %s %s\n", (*s.n)[1], s.n[1][0], (**s.nn)[1], (*s.nn)[1][1]);
  typeof(&a) t1 = &a; typeof(p) t2 = b; typeof(&p) t3 = &p; typeof(&b) t4 = &b; typeof(s.a) t5 = pp; typeof(*s.a) t6 = b; typeof(&c34[1]) t7 = &c34[1]; typeof(r) t8 = ra; typeof(&s.g[0]) t9 = s.g; typeof(n) tn = nm;
  printf("%d %d %d %d %d %d %d %d %d %s\n", (*t1)[3], t2[1][0], (*t3)[1][1], (*t4)[1][2], (*t5)[1][3], t6[1][2], (*t7)[2][3], t8[1][1].x, (*t9)[1][2], tn[1][1]);
  printf("%d %d %d %d %d\n", (int)sizeof *t1, (int)sizeof *t4, (int)sizeof **t5, (int)sizeof *t7, (int)sizeof *t8);
  printf("%d %d %d %d %d %d\n", C(typeof(&a), P4), C(typeof(&a), A4 *), C(typeof(&a), int *), C(typeof(p), int (*)[4]), C(typeof(p), int (*)[5]), C(typeof(pp), PP4));
  printf("%d %d %d %d %d\n", C(typeof(a), A4), C(typeof(a), typeof(&a[0])), C(typeof(&a[0]), int *), C(PP4, PP4b), C(typeof(&b), int (*)[2][4]));
  printf("%d %d %d\n", C(typeof(*p), A4), C(typeof(*&a), A4), C(typeof(**pp), int[4]));
  typeof(*p) cp = {9, 8, 7, 6}; typeof(**pp) cq = {5}; printf("%d %d %d\n", cp[2], (int)sizeof cp, (int)sizeof cq);
  printf("%d %d\n", _Generic(&a, int (*)[4]: 1, default: 0), _Generic(pp, int (**)[4]: 1, default: 0));
  printf("%d %d %d %d %d %d\n", _Generic(p, int *: 1, int (*)[5]: 2, P4: 3, default: 0), _Generic(pp, int **: 1, int (**)[3]: 2, PP4b: 3, default: 0), _Generic(c34, int (*)[3][4]: 4, default: 0), _Generic(n, const char *(*)[2]: 5, default: 0), _Generic(r, R *: 1, RA *: 6, default: 0), _Generic(*p, int *: 7, default: 0));
  typeof(*r) rc = {{3, 4}}; typeof(*n) nc = {"q", "w"}; typeof(c34[1]) c1m = {{1}, {2}}; typeof(*c34) c2m = {{0}, {5}}; printf("%d %d %s %d %d %d %d %d\n", rc[0].x, (int)sizeof rc, nc[1], (int)sizeof nc, c1m[1][0], (int)sizeof c1m, c2m[1][0], (int)sizeof c2m);
  int m = 4, (*v)[m] = b, k = 3, (**w)[4] = &p, (*x)[3][4] = c34, *y = a, (*z[2])[4] = {b, b + 1}; printf("%d %d %d %d %d %d %d\n", v[1][1], (int)sizeof *v, (*w)[1][2], x[1][2][3], y[2], z[1][0][3], k);
  for (int i = 0, (*f)[4] = b; i < 2; i++) printf("%d ", f[i][i]); printf("\n");
  static int (*s1)[4] = b, (**s2)[4] = &s1; printf("%d %d\n", (*s2)[1][3], (int)sizeof **s2);
  const char **(*cc)[1], *c1 = "zz", **c2 = &c1, **arr[1] = {c2}; cc = &arr; printf("%s %c %c\n", *(*cc)[0], **(*cc)[0], ***cc[0]);
  unsigned char u1 = 200, *u2 = &u1, **ua[2][2] = {{&u2, &u2}, {&u2, &u2}}, **(*uq)[2] = ua; printf("%d %d %d %d %d\n", ****ua, ***ua[1], **(*(uq + 1))[1], ****(uq + 1), **uq[1][1] + 1);
  return 0; }
