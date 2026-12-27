/* Inline asm that would not assemble for this target, in a statement no
   path reaches (after `return`, or `if (constant) return`), is dropped as
   gcc drops it: Linux's flag_is_changeable_p has its 32-bit pushfl/popl
   after `if (!IS_ENABLED(CONFIG_X86_32)) return true;`. A label after the
   return makes the code reachable again. */
#include <stdio.h>
#define IS_ENABLED_X86_32 0
static int changeable(unsigned flag)
{
    unsigned f1, f2;
    if (!IS_ENABLED_X86_32)
        return 1;
    asm volatile("pushfl\n\tpopl %0\n\tmovl %0, %1\n\txorl %2, %0\n\tpushl %0\n\tpopfl"
                 : "=&r"(f1), "=&r"(f2) : "ir"(flag));
    return (f1 ^ f2) & flag;
}
int plain(int x)
{
    return x + 1;
    asm volatile("popl %0" : "=r"(x));
}
int reach(int x)
{
    if (x > 5) goto again;
    return x;
again:
    asm volatile("addl $2, %0" : "+r"(x));
    return x;
}
int main(void)
{
    printf("%d %d %d %d\n", changeable(1u << 21), plain(4), reach(3), reach(7));
    return 0;
}
