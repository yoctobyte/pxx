#include <stdio.h>
#include <stddef.h>
struct In { int x, y[4]; };
struct S { int a, b; struct In in; } s = { 3, 4, { 5, { 6, 7, 8, 9 } } }, *ps = &s, as[3];
char c = 'x'; int d2[4] = { 1, 2, 3, 4 };
int fn(void) { return 9; }
long v = (long)&c;
unsigned long v2 = (unsigned long)(&c);
long v3 = (long)&c + 2;
char *v4 = (char *)&s.b;
unsigned long v5 = (unsigned long)&s.in.y[2];
long v6 = (long)&as[2].b, v7 = (long)&d2[1] - 4;
unsigned long w[3] = { (unsigned long)&s.b, (unsigned long)&d2[3], offsetof(struct S, in.y[1]) };
unsigned long f1 = (unsigned long)&fn, o1 = offsetof(struct S, in) + 1;
long e1 = (long)&c != 0, g1 = (long)d2, g2 = (long)fn;
static const int sc = 6; int sd = 5 + 2;
static int *const tab[] = { &d2[1], (int *)&s.a };
int main(void)
{
    struct S l = { 1, 2 };
    struct S *p = &l;
    printf("%d %d %d %d\n", s.a, ps->b, p->b, l.a);
    printf("%d %d %d\n", v == (long)&c, v2 == (unsigned long)&c, v3 == (long)(&c + 2));
    printf("%d %d %d %d\n", *(int *)v4, *(int *)v5, v6 == (long)&as[2].b, *(int *)v7);
    printf("%d %d %d %d %d\n", *(int *)w[0], *(int *)w[1], (int)w[2], ((int (*)(void))f1)(), (int)o1);
    printf("%d %d %d\n", (int)e1, *tab[0], *tab[1]);
    printf("%d %d %d\n", g1 == (long)d2, ((int (*)(void))g2)(), sd + sc);
    return 0;
}
