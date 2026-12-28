/* `x &= 0;` (or `x = 0;`) as a top-level statement makes every later read
   of x a 0, and a branch that becomes dead no longer counts its writes:
   Linux's fpu__restore_sig, where gcc drops the ia32 path entirely. The
   cases that must NOT fold run too: a goto before the kill, a label in a
   dead arm, an address taken, a later write that is not 0, and the right
   operand of a bitwise `&`, which still runs. The program links only if
   the dead call is gone. */
#include <stdio.h>
#include <stdbool.h>

static int calls;
/* declared and never defined: only a dead path calls it, so the program
   links only if the fold dropped it (as gcc does) */
extern void ia32_only(void);
static int side(void) { calls++; return 1; }

static int restore(int frame, int on)
{
    bool fx = false;
    int r = 10;
    frame &= (0 || 0);
    if (frame && side()) {
        fx = true;
        r = 99;
    }
    if (fx) { ia32_only(); r += 1000; }
    if (on) r += frame + 1;
    return r;
}

static int jumped(int x, int n)
{
    if (n > 0) goto later;
    x &= 0;
later:
    return x;
}

static int dead_label(int n)
{
    int s = 0;
    if (n == 2) goto in;
    if (0) {
in:
        s = 7;
    }
    return s;
}

static int addressed(int x)
{
    int *p = &x;
    x &= 0;
    *p = 5;
    return x;
}

static int rewritten(int x, int y)
{
    x &= 0;
    if (y) x = y;
    return x;
}

static int bitwise(int x)
{
    x &= 0;
    return x & side();
}

int main(void)
{
    printf("%d %d %d|", restore(1, 0), restore(1, 1), calls);
    printf("%d %d|", jumped(6, 1), jumped(6, 0));
    printf("%d %d|", dead_label(2), dead_label(1));
    printf("%d|", addressed(9));
    printf("%d %d|", rewritten(3, 0), rewritten(3, 8));
    int b = bitwise(4);
    printf("%d %d\n", b, calls);
    return 0;
}
