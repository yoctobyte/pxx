/* emms (0F 77): kernel_fpu_begin_mask in arch/x86/kernel/fpu/core.c. */
#include <stdio.h>
int main(void)
{
    int x = 41;
    __asm__ volatile("emms" : : : "memory");
    printf("%d\n", x + 1);
    return 0;
}
