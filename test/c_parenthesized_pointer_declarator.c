/* `T (*name)` as a parameter or variable is `T *name`: the parentheses are
   redundant (gcc 4.7.4 caller-save.c `HARD_REG_SET (*to_save)`). pxx read it
   as a function pointer, so `*to_save` gave the slot address and the bit
   tests failed; the cc1 it built crashed in insert_save.
   bug-c-a-parenthesized-pointer-declarator-was-a-function-pointer */
#include <stdio.h>
typedef unsigned long HARD_REG_SET;
#define TEST_HARD_REG_BIT(SET, BIT) (!!((SET) & ((HARD_REG_SET) 1 << (BIT))))
static int ins(int before_p, int regno, HARD_REG_SET (*to_save), int *save_mode)
{
    int i, j, numregs = 0;
    for (i = 4; i > 0; i--) {
        int ok = 1;
        for (j = 0; j < i; j++)
            if (! TEST_HARD_REG_BIT (*to_save, regno + j)) { ok = 0; break; }
        if (!ok) continue;
        numregs = i; break;
    }
    return numregs * 10 + save_mode[regno] + before_p;
}
typedef unsigned long R;
static int a(R (*p)) { return (int)*p; }
static int b(int (*q), int n) { return q[n] + *q; }
int main(void)
{
    HARD_REG_SET s = 0x1cUL;
    int modes[8] = {0, 1, 2, 3, 4, 5, 6, 7};
    R r = 41; int v[3] = {5, 6, 7};
    int (*pv) = v;
    printf("%d %d %d\n", ins(0, 2, &s, modes), ins(1, 3, &s, modes), ins(0, 4, &s, modes));
    printf("%d %d %d\n", a(&r), b(v, 2), pv[1]);
    return 0;
}
