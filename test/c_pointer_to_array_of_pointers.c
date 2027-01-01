/* bug-c-pointer-to-array-shapes-that-are-still-lost */
#include <stdio.h>
typedef char *(*NP)[2]; typedef short *(*SP)[3]; typedef char *NA[2];
char *nm[2][2] = {{"ab", "cd"}, {"ef", "gh"}}; short u = 7, v = -9, *sa[2][3] = {{&u, &v, &u}, {&v, &u, &v}};
struct S { NP a, *b; SP c, *d; NA *e, **f; };
NP *fr(NP *x) { return x; }
int main(void) { NP p = nm, *pp = &p; SP s = sa, *ss = &s; NA *q = nm, **qq = &q; struct S x = {nm, &p, sa, &s, nm, &q}, *y = &x;
  printf("%s %s %c %c\n", (*p)[1], p[1][0], *(*p)[1], *p[1][1]);
  printf("%s %s %c %d\n", (**pp)[1], (*pp)[1][0], *(**pp)[1], (int)sizeof **pp);
  printf("%d %d %d %d\n", *(*s)[1], *s[1][1], *(**ss)[1], *(*ss)[1][1]);
  printf("%s %s %c\n", (*x.a)[1], (**y->b)[1], *(*y->b)[1][1]);
  printf("%d %d %d %d\n", *(*x.c)[1], *(**y->d)[1], *(*x.d)[1][1], (int)sizeof **y->d);
  printf("%s %s %s\n", (*x.e)[1], (**y->f)[1], (*x.f)[1][0]);
  printf("%s %s %c\n", (**fr(pp))[1], (*fr(pp))[1][0], *(*fr(&p))[1][1]);
  printf("%s %s\n", (*q)[1], (**qq)[0]);
  typeof(p) t1 = nm; typeof(pp) t2 = &p; typeof(x.d) t3 = &s; printf("%c %c %d\n", *(*t1)[1], *(**t2)[1], *(**t3)[1]);
  return 0; }
