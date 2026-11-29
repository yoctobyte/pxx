/* SPDX-License-Identifier: Zlib */
/* A subscript of pointer arithmetic on a struct: `(p + n)[i]`. Its record
   was lost (REC_NONE), so sizeof answered 8 for any struct and systemd's
   typesafe_qsort(p + i, ...) sorted with the wrong element size. Sizes,
   members past offset 0, typeof, stride and the qsort. Row c_spa26, against
   gcc. bug-c-a-subscript-of-pointer-arithmetic-on-a-struct-has-no-record */
#include <stdio.h>
#include <stdlib.h>

struct n4 { int v; };
struct n12 { int a; char c; short s; int b; };
struct n24 { long x; char name[9]; int y; };

static int cmp4(const struct n4 *a, const struct n4 *b) { return a->v - b->v; }
typedef int (*comparison_fn_t)(const void *, const void *);
#define typesafe_qsort(p, n, func) ({ \
    int (*_func_)(const typeof((p)[0])*, const typeof((p)[0])*) = func; \
    qsort((p), (n), sizeof((p)[0]), (comparison_fn_t) _func_); })

int main(void)
{
    struct n4 a[5] = { {9}, {3}, {1}, {2}, {0} }, *pa = a;
    struct n12 b[3] = { {1, 'x', 2, 3}, {4, 'y', 5, 6}, {7, 'z', 8, 9} }, *pb = b;
    struct n24 c[2] = { {10, "first", 11}, {20, "second", 21} }, *pc = c;
    int i = 1;

    printf("%d %d %d %d\n", (int)sizeof((pa + 0)[0]), (int)sizeof((pb + 1)[0]),
           (int)sizeof((pc + 1)[0]), (int)sizeof((1 + pb)[0]));
    printf("%d %d %d\n", (int)sizeof((pb - 0)[i]), (int)sizeof((pb + i)[0].s),
           (int)sizeof((pc + 0)[1].name));
    printf("%d %c %d %d\n", (pb + 1)[0].a, (pb + 1)[0].c, (pb + 1)[0].s, (pb + 1)[0].b);
    printf("%d %d %s %d\n", (pb + 0)[2].b, (1 + pb)[1].s, (pc + 1)[0].name, (pc + 0)[1].y);
    printf("%ld %d\n", (long)((char *)&(pb + 1)[1] - (char *)pb), (int)((&(pc + 0)[1]) - pc));
    {
        typeof((pb + 1)[0]) t = (pb + 1)[1];
        typeof((pc + 0)[0]) *tp = &(pc + 1)[0];
        printf("%d %d %d %s\n", t.b, (int)sizeof t, tp->y, tp->name);
    }
    (pb + 1)[1].b = 99;
    printf("%d\n", b[2].b);

    typesafe_qsort(pa + 1, 4, cmp4);
    printf("%d %d %d %d %d\n", a[0].v, a[1].v, a[2].v, a[3].v, a[4].v);
    return 0;
}
