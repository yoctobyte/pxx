/* `__attribute__((section(".bss..page_aligned"), aligned(4096)))` (Linux's
   __page_aligned_bss: page tables, the boot stacks). The lexer found the
   word "aligned" inside the section's name first and read it as a bare
   `aligned`, 16: the object lost its page alignment. A named section also
   capped its alignment at the natural one (8), whatever the object asked.
   The row reads the section's alignment, and the symbol's address mod 4096
   after a link. */
#include <stdio.h>
#include <stdint.h>
char page[4096] __attribute__((section(".bss..page_aligned"), aligned(4096)));
char odd[1] __attribute__((section(".data.aligned_odd"))) = { 1 };
int main(void)
{
    printf("%d %d\n", (int)((uintptr_t)page % 4096), odd[0]);
    return 0;
}
