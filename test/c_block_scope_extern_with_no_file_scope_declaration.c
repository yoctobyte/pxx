/* `extern T name;` inside a function, with no file-scope declaration of name
   in this translation unit before it (Nilix fs/ext2.c: boot_epoch, defined
   in another file). Before 2026-11-12 the first use was "undeclared
   identifier". Here the definitions come later in the same file, so the
   program runs; the Makefile row also compiles it with -dNO_DEFINITIONS as an
   object and checks boot_epoch is an UND import. Output is gcc's.
   A pointer to functions or to an array (`extern int (**ops_p)(void *);`,
   rumpnic) was skipped by the hoist and undeclared until 2026-12-13. */
#include <stdio.h>
#include <stdint.h>

static uint64_t later(void)
{
    extern uint64_t boot_epoch;
    extern int counts[];
    extern int (**ops_p)(void *);
    extern int (*rowp)[4];
    return boot_epoch + (uint64_t)counts[2] + (uint64_t)ops_p[1]((void *)0) + (uint64_t)(*rowp)[3];
}

#ifndef NO_DEFINITIONS
uint64_t boot_epoch = 1700000000;
int counts[4] = { 1, 2, 3, 4 };
static int ten(void *p) { (void)p; return 10; }
static int one(void *p) { (void)p; return 1; }
static int (*ops[2])(void *) = { one, ten };
int (**ops_p)(void *) = ops;
int (*rowp)[4] = &counts;

int main(void)
{
    boot_epoch += 5;
    printf("%llu\n", (unsigned long long)later());
    return 0;
}
#else
uint64_t use_it(void) { return later(); }
#endif
