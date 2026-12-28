/* A goto out of a __attribute__((cleanup(fn))) variable's scope runs fn, as
   gcc does: out of a for-init scope (Linux's scoped_guard), out of two
   nested blocks newest first, backward out of a block on every pass, and
   the kernel's goto err past a __free() pointer. A goto inside the same
   scope runs nothing. The cleanup ran only at the block's end, so a goto
   out skipped it: an unlock or kfree never happened. */
#include <stdio.h>
static int n;
static void done(int *p) { n = n * 10 + *p; }
/* goto out of a for-init (scoped_guard) scope */
static int a(int x)
{
    for (int g __attribute__((cleanup(done))) = 1; 1; ) {
        if (x) goto out;
        n += 100;
        break;
    }
    n += 1000;
out:
    return n;
}
/* goto out of two nested blocks, past two cleanups */
static int b(void)
{
    {
        int p __attribute__((cleanup(done))) = 2;
        {
            int q __attribute__((cleanup(done))) = 3;
            goto out;
        }
    }
out:
    return n;
}
/* goto inside the same scope: no cleanup */
static int c(void)
{
    int p __attribute__((cleanup(done))) = 4;
    goto mid;
    n += 5000;
mid:
    return n;
}
/* backward goto out of a block: the cleanup runs each pass */
static int d(void)
{
    int i = 0;
again:
    {
        int p __attribute__((cleanup(done))) = 5;
        if (++i < 3) goto again;
    }
    return n;
}
/* goto err past a __free()-style pointer, kernel shape */
static void freep(char **p) { if (*p) n = n * 10 + 6; }
static int e(int fail)
{
    static char buf[4];
    int ret = 0;
    {
        char *m __attribute__((cleanup(freep))) = buf;
        if (fail) { ret = -12; goto err; }
    }
    return ret;
err:
    return ret * 100 + n;
}
int main(void)
{
    n = 0; int ra = a(1); int na = n;
    n = 0; int ra0 = a(0); int na0 = n;
    n = 0; b(); int nb = n;
    n = 0; c(); int nc = n;
    n = 0; d(); int nd = n;
    n = 0; int re = e(1);
    printf("%d %d %d %d %d %d %d %d\n", ra, na, ra0, na0, nb, nc, nd, re);
    return 0;
}
