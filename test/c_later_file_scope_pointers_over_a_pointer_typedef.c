/* Output as gcc. bug-c-a-later-struct-member-takes-the-first-ones-pointer-level */
#include <stdio.h>
typedef int *IP; typedef struct pt { int x, y; } pt; typedef pt *PP; typedef int (*fn)(int); typedef void *VP; typedef const char *CP; typedef short *SP; typedef int row[5];
static int tw(int x) { return 2 * x; } int ga[5] = { 1, 2, 3, 4, 5 }; pt gt[2] = { { 1, 2 }, { 3, 4 } }; short gs[3] = { -1, -2, -3 };
IP a = ga, *b = &a, c = ga + 1, **d = &b, e[2] = { ga, ga + 3 }, *f[2] = { &a, &c }; PP p = gt, *q = &p, r = gt + 1; fn g = tw, *h = &g, i = tw; VP v = ga, *w = &v; CP s = "ab", *t = &s, u[2] = { "x", "yz" }; SP k = gs, *l = &k, m = gs + 1; row n = { 1, 2 }, *o = &n; static IP sa, *sb = &sa; extern IP a, *b;
int main(void) { sa = ga; printf("%d %d %d %d %d %d\n", (*b)[1], c[1], (**d)[2], e[1][1], (*f[1])[1], (*sb)[4]); printf("%d %d %d\n", (*q)[1].y, (*q)->x, r->y); printf("%d %d %d\n", g(1), (*h)(2), i(3)); printf("%d %s %c %s\n", *(int *)*w, *t, (*t)[1], u[1]); printf("%d %d %d %d\n", (*l)[1], m[1], (int)sizeof **l, (int)sizeof *m); printf("%d %d\n", (*o)[1], (int)sizeof *o); *(*b + 2) = 9; printf("%d %d\n", ga[2], ga[3]); return 0; }
