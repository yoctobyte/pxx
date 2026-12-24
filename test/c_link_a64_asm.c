/* The C side of test/c_link_a64_asm.S, linked by pxx --link for aarch64.
   feature-aarch64-kernel-mode-codegen */
#include <stdio.h>

int counter = 77;
long asm_counter_page(void);
long asm_load_lo12(void);
long asm_literal(void);
long asm_branches(long);
long asm_adr_tail(void);

long c_add_one(long x) { return x + 1; }

int main(void)
{
    printf("page %ld\n", asm_counter_page());
    printf("lo12 %ld\n", asm_load_lo12());
    printf("literal %lx\n", asm_literal());
    printf("branches %ld %ld %ld %ld\n", asm_branches(0), asm_branches(7), asm_branches(200), asm_branches(4));
    printf("adr+tail %lx\n", asm_adr_tail());
    return 0;
}
