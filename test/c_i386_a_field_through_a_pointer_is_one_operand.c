/* i386: a field or a constant index of what a pointer local points at is
   one memory operand, [reg+disp], for a load, a store and a constant store:
   no `add eax, n` to form the address first. Widths 1, 2 and 4, signed and
   unsigned, a nested struct, an array element past the first. */
#include <stdio.h>

struct inner { short h; signed char c; unsigned char u; };
struct outer {
    int a;
    short b;
    signed char c;
    unsigned char u;
    int d[4];
    struct inner n[2];
};

void fo_fill(struct outer *p, int v)
{
    p->a = v;
    p->b = v + 1;
    p->c = -v;
    p->u = 200;
    p->d[0] = 3;
    p->d[3] = v * 2;
    p->n[1].h = -7;
    p->n[1].c = -5;
    p->n[0].u = 250;
}

int fo_total(struct outer *p)
{
    return p->a + p->b + p->c + p->u + p->d[0] + p->d[3] + p->n[1].h + p->n[1].c + p->n[0].u;
}

int main(void)
{
    struct outer x = { 0 };
    fo_fill(&x, 11);
    printf("%d %d %d %d %d %d %d %d %d %d\n", fo_total(&x), x.a, x.b, x.c, x.u, x.d[3],
           x.n[1].h, x.n[1].c, x.n[0].u, x.d[1]);
    return 0;
}
