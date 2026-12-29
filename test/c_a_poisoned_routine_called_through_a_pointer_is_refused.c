/* A routine whose inline asm pxx does not encode is poisoned: its asm is
 * dropped, so a direct call is refused. Its ADDRESS is refused too: a call
 * through the pointer ran the body without the asm, silently. Taken in a
 * body (a local pointer, an argument, the body after its use) and in a
 * static initializer (-DGLOBAL_INIT: that refusal ends the compile). */
#include <stdio.h>

static int v;
static void late(void);
static void run(void (*q)(void)) { q(); }

static void early(void) { __asm__ volatile("frobnicate %0" : "+m"(v)); }
#ifdef GLOBAL_INIT
void (*gp)(void) = early;
#endif

int main(void) {
    void (*p)(void) = early;
    p();
    run(late);
#ifdef GLOBAL_INIT
    gp();
#endif
    printf("%d\n", v);
    return 0;
}

static void late(void) { __asm__ volatile("frobnicate %0" : "+m"(v)); }
