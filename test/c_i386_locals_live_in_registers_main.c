/* gcc -m32 main for c_i386_locals_live_in_registers.c. rl_bump clobbers
   ebx, esi and edi as a callee may (it saves and restores them). */
#include <stdio.h>

int rl_loop(int n);
int rl_bytes(const char *s);
int rl_escape(int a);

int rl_bump(int v)
{
    int r;
    __asm__ volatile("xchg %%ebx, %%esi\n\txchg %%esi, %%edi" : : : "ebx", "esi", "edi");
    r = v + 1;
    return r;
}

int main(void)
{
    printf("%d %d %d %d %d\n", rl_loop(40), rl_bytes("aabbbcd"), rl_bytes("abxq"), rl_escape(5), rl_escape(-3));
    return 0;
}
