/* i386: a constant array index is a constant offset added to the base, and a
   constant stored through an address is the store's immediate. Every
   element width, a 2-D array, a pointer with a negative and a large index,
   and constants wider than the element (truncated as C converts them).
   Values are gcc -m32's. */
#include <stdio.h>

static char cs[8];
static short ss[6];
static int is[5];
static unsigned char big[70000];
static int grid[3][4];
static const char *names[3] = {"zero", "one", "two"};

static int sum_mid(int *p)
{
    p[-1] = 100;
    p[0] = -1;
    p[2] = (int)0x80000000u;
    return p[-1] + p[0] + (p[2] < 0);
}

int main(void)
{
    cs[0] = 'a'; cs[7] = 0x1ff; cs[3] = -2;
    ss[0] = 0x12345; ss[5] = -3;
    is[0] = 7; is[4] = 0x7fffffff;
    big[0] = 1; big[69999] = 300;
    grid[0][0] = 1; grid[2][3] = 23; grid[1][2] = 12;
    printf("%d %d %d %d %d\n", cs[0], cs[7], cs[3], ss[0], ss[5]);
    printf("%d %d %d %d\n", is[0], is[4], big[0], big[69999]);
    printf("%d %d %d %s %c\n", grid[0][0], grid[2][3], grid[1][2], names[2], names[1][2]);
    {
        int m = sum_mid(&is[2]);
        printf("%d %d %d\n", m, is[1], is[2]);
    }
    return 0;
}
