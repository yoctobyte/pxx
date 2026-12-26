/* A C string literal as a register argument loads straight into its
   register (lea reg, [rip+lit]), with no push rax / pop reg; the call
   still sees every literal in its own argument.
   feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc */
#include <stdio.h>
#include <string.h>
int lit_args(int k)
{
    int r = strcmp("alpha", "beta");
    printf("%s %d %s %d\n", "one", k, "two", r < 0);
    return (int)strlen("three") + (int)strspn("aab", "a");
}
int main(void)
{
    printf("%d\n", lit_args(7));
    return 0;
}
