/* `switch (c = *p, len = f (c), c)`: the controlling expression is an
   expression, comma included (gcc 4.7.4 recog.c and reload.c). */
#include <stdio.h>
static int width(int c) { return c == 'x' ? 2 : 1; }
int main(void)
{
    const char *p = "axb";
    int c, len, n = 0;
    while (*p)
    {
        switch (c = *p, len = width(c), c)
        {
        case 'a': n += 1; break;
        case 'x': n += 10 * len; break;
        default: n += 100;
        }
        p++;
    }
    printf("%d %d\n", n, len);
    return 0;
}
