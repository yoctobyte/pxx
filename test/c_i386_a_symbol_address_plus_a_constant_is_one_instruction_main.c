/* gcc -m32 side of c_i386_a_symbol_address_plus_a_constant_is_one_instruction.c */
#include <stdio.h>

struct pt { int x, y; short tag; char name[6]; };

int lp_shared[4] = {0, 2, 0, 0};
int lp_weak[4] = {1, 2, 3, 4};
extern int lp_before[3];
extern struct pt lp_global;
int lp_fields(void);
int lp_extern(void);
int *lp_end(void);
int lp_grid(void);

int main(void)
{
    int f = lp_fields();
    int e = lp_extern();
    printf("%d %d %s %d %d %d %d %d\n", f, lp_global.y, lp_global.name, e, lp_shared[3],
           (int)(lp_end() - lp_before), lp_grid(), lp_weak[2]);
    return 0;
}
