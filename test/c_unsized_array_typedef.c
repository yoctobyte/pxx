/* `typedef T name[];` is an array type of unknown size, completed by each
   object's initialiser. pxx skipped the `[]` and recorded the typedef as T
   itself, so `static const name x = {1,2,3}` was one T: sizeof was wrong,
   x[2] read past it, and a struct-element version was refused or crashed.
   AMD's rc_calc_fpu qp_table is this shape. File-scope and block-scope
   objects, scalar and struct elements, a nested array member, and a pointer
   to the typedef'd array decaying. Same output as gcc.
   bug-c-an-unsized-array-typedef-declares-one-element */
#include <stdio.h>

typedef int ia[];
static const ia x = { 1, 2, 3 };

struct e { int a, b; };
typedef struct e et[];
static const et y = { { 1, 2 }, { 3, 4 } };

typedef int qp_set[3];
struct qp_entry { float bpp; const qp_set qps; };
typedef struct qp_entry qp_table[];
static const qp_table qp_444 = { { 1, { 1, 2, 3 } }, { 2, { 4, 5, 6 } }, { 3.5, { 7, 8, 9 } } };

static int pick(int sel)
{
    const struct qp_entry *table = NULL;
    int table_size = 0;
    switch (sel) {
    case 1:
        table = qp_444;
        table_size = sizeof(qp_444) / sizeof(*qp_444);
        break;
    }
    return table_size * 100 + (table ? table[2].qps[1] * 10 + (int)table[2].bpp : 0);
}

int main(void)
{
    const int *p = x;
    printf("%d %d %d\n", (int)sizeof(x), x[2], p[1]);
    printf("%d %d %d\n", (int)sizeof(y), y[1].a, y[0].b);
    printf("%d %d\n", pick(1), (int)sizeof(qp_444));
    static const ia sx = { 1, 2, 3, 4 };
    ia z = { 7, 8 };
    et ze = { { 5, 6 }, { 7, 8 }, { 9, 10 } };
    printf("%d %d %d %d %d\n", (int)sizeof(sx), sx[3], z[1] + (int)sizeof(z), (int)sizeof(ze), ze[2].b);
    return 0;
}
