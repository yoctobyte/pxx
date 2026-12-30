/* `x &= constant` of a local folds like `x = x & constant`: a branch the
   fold makes dead goes, with the call in it, as gcc drops it at -O2. The
   compound form reused one node for the target and the read, which the
   const-local fold took for `b++` of a _Bool and refused; Linux's
   fpu/signal.c (`ia32_fxstate &= IS_ENABLED(...)`) then kept calls to
   functions a 64-bit tinyconfig does not build.
   The Makefile row counts the undefined references (0) and runs main.
   bug-c-a-compound-assignment-stops-the-const-local-fold */
#include <stdbool.h>
#include <stdio.h>

void never_built_a(void);
void never_built_b(void);

static int mask_bool(void *a, void *b)
{
    bool x = (a != b);
    x &= (0 || 0);
    if (x)
        never_built_a();
    return 1;
}

static int mask_int(int v)
{
    int m = v + 1;
    m &= 0;
    if (m)
        never_built_b();
    return 2;
}

int main(int argc, char **argv)
{
    int s = 0;
    (void)argv;
    s += mask_bool(&s, &argc);
    s += mask_int(argc);
    printf("%d\n", s);
    return 0;
}
