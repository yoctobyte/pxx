/* A static function defined before its callers, every call of which passes
   the same integer literal for a parameter, reads that parameter as the
   literal, as gcc's inliner makes it: Linux's __fpu_restore_sig, whose
   ia32 path (and its call to a function that does not exist in a 64-bit
   kernel) is dead because fpu__restore_sig always passes false. The
   program links only if that dead call is gone. The rest must keep the
   parameter: calls that disagree, an address taken, recursion, a name
   in a string, a caller compiled later that passes another literal, and
   one defined earlier that is still waiting when the callee compiles. */
#include <stdio.h>
#include <stdbool.h>

extern void only_on_ia32(void);   /* never defined */
static int hits;

static int restore(int v, bool ia32)
{
    if (!ia32)
        return v + 1;
    only_on_ia32();
    return v - 1;
}

static int disagree(int v, int mode)
{
    if (mode) return v * 10;
    return v;
}

static int taken(int v, int mode)
{
    if (mode) return v * 100;
    return v;
}

static int recur(int n, int step)
{
    if (n <= 0) return 0;
    return step + recur(n - 1, step);
}

static int named(int v, int mode)
{
    if (mode) return v + 7;
    return v;
}
static const char *who = "named";

static int late_callee(int v, int mode)
{
    hits++;
    if (mode == 3) return v * 3;
    return -v;
}

static int late_caller(int v, int k)
{
    return late_callee(v, 3) + k;
}

/* main passes 1; a static caller compiled after it passes 2 */
static int mixed(int v, int mode)
{
    if (mode == 1) return v + 100;
    return v + 200;
}
static int mixed_caller(int v, int k)
{
    return mixed(v, 2) + k;
}

/* a static caller defined BEFORE its callee passes 2, main passes 1: the
   callee compiles while that caller still waits */
static int early_callee(int v, int mode);
static int early_caller(int v, int k)
{
    return early_callee(v, 2) + k;
}
static int early_callee(int v, int mode)
{
    if (mode == 1) return v + 1000;
    return v + 2000;
}

int main(void)
{
    int (*fp)(int, int) = taken;
    printf("%d %d|", restore(4, false), restore(9, 0));
    printf("%d %d|", disagree(2, 0), disagree(2, 1));
    printf("%d %d|", taken(3, 0), fp(3, 1));
    printf("%d|", recur(4, 5));
    printf("%d %s|", named(1, 0), who);
    printf("%d %d|", late_caller(2, 1), late_caller(5, 0));
    printf("%d|", hits);
    printf("%d %d|", mixed(1, 1), mixed_caller(1, 0));
    printf("%d %d\n", early_callee(1, 1), early_caller(1, 0));
    return 0;
}
