/* i386: a statement that stores a local leaves it in eax, so the next
   statement's first `mov eax, [local]` is dropped. Not across a label (a
   loop head, a join): that keeps the load. At the shared function exit the
   result load goes too, and a later return that jumps there brings the
   result in eax itself. Values are gcc -m32's. */
#include <stdio.h>

static int chain(int a)
{
    int x = a + 1;
    int y = x * 3;
    int z = y - x;
    return z + y;
}

static int loop_head(int n)
{
    int i = 0, s = 7;
    s = s * 2;
    while (i < n) {          /* the head is a label: s is reloaded there */
        s = s + i;
        i++;
    }
    return s;
}

static int exits(int a)
{
    int r = a * 5;
    if (a > 10)
        return r - 1;        /* jumps to the shared exit */
    r = r + 2;
    return r;
}

static int join(int a)
{
    int t = a > 3 ? a * 2 : a - 9;
    t = t + 1;
    return t;
}

int main(void)
{
    volatile int v = 4;
    printf("%d %d %d %d %d %d %d\n", chain(v), loop_head(v), loop_head(0),
           exits(v), exits(v * 5), join(v), join(v - 2));
    return 0;
}
