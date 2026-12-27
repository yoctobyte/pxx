/* `pushq $1f`, the absolute address of a local label (Linux's
   iret_to_self in asm/sync_core.h: iretq to the next instruction, which a
   user process may do too). pxx pushes it from a rip-relative lea, with
   the same registers and flags after. */
#include <stdio.h>
static inline __attribute__((__always_inline__)) void iret_to_self(void)
{
    unsigned int tmp;
    asm volatile("mov %%ss, %0\n\t"
                 "pushq %q0\n\t"
                 "pushq %%rsp\n\t"
                 "addq $8, (%%rsp)\n\t"
                 "pushfq\n\t"
                 "mov %%cs, %0\n\t"
                 "pushq %q0\n\t"
                 "pushq $1f\n\t"
                 "iretq\n\t"
                 "1:"
                 : "=&r"(tmp) : : "cc", "memory");
}
int main(void)
{
    long a = 5, b;
    asm volatile("movq $7, %%rax\n\tpushq $2f\n\tpopq %0\n2:" : "=r"(b) : : "rax");
    iret_to_self();
    printf("%ld %d\n", a, b != 0);
    return 0;
}
