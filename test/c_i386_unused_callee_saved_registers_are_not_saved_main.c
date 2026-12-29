/* gcc -m32 side of c_i386_unused_callee_saved_registers_are_not_saved.c:
   each pxx function called through the harness (_check.S), its result and
   the mask of callee-saved registers it changed (0 = preserved). */
#include <stdio.h>

int cs_call(int (*f)(int), int arg, int *ret);
int cs_plain(int a);
int cs_returns(int a);
int cs_loop(int n);
int cs_wide(int a);
int cs_copy(int a);
int cs_cpuid(int a);
int cs_clobber(int a);

static void one(const char *name, int (*f)(int), int arg)
{
    int r = 0;
    int m = cs_call(f, arg, &r);
    printf("%s %d %d\n", name, r, m);
}

int main(void)
{
    one("plain", cs_plain, 41);
    one("returns", cs_returns, -5);
    one("returns", cs_returns, 0);
    one("returns", cs_returns, 5000);
    one("returns", cs_returns, 21);
    one("loop", cs_loop, 300);
    one("wide", cs_wide, 77777);
    one("copy", cs_copy, 5);
    one("cpuid", cs_cpuid, 1);
    one("clobber", cs_clobber, 1);
    return 0;
}
