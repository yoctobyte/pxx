/* i386: `x op= k` as a statement on an int local or value parameter is one
   `op dword [ebp+off], imm`, where it was a load, the op and a store. Every
   operator it covers (+ - & | ^), byte and dword constants, a parameter, an
   unsigned local, a loop counter; and the forms that must not change: the
   assignment used as a value, and a long long local. Values are gcc -m32's. */
#include <stdio.h>

static int ops(int p)
{
    int a = 1000, i, n = 0;
    unsigned u = 0xf0f0f0f0u;
    long long w = 5;
    p += 7;
    p -= 300000;
    a |= 0x30;
    a &= ~1;
    a ^= 0x55;
    a += -129;
    u ^= 0x80000001u;
    u -= 1;
    w += 0x100000000LL;
    for (i = 0; i < 10; i += 3)
        n += 2;
    printf("%d %d %u %lld %d %d\n", p, a, u, w, n, i);
    return a;
}

int main(void)
{
    int x = 4, y;
    y = (x += 3);
    printf("%d %d\n", x, y);
    printf("%d\n", ops(41));
    return 0;
}
