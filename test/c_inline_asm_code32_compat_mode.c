/* .code32 inside an x86-64 inline asm template, as Rainyday's
   user/syscall32test.c uses it: lretq into 32-bit compat mode (selector
   0x23 on Linux), 32-bit code that stores to a global by ABSOLUTE address
   and pushes a label's address (through %ss: Linux leaves %ds null in a
   64-bit process, so a plain data access faults in compat mode), then lret back to 64-bit (0x33).
   On a Linux host this runs: the 32-bit part writes 0x5a5a into `result`
   and returns. Prints the same under gcc.
   feature-c-inline-asm-code32-mode */
#include <stdio.h>
#include <stdint.h>

volatile uint32_t result;
uint64_t saved_rsp;
static char stack[65536] __attribute__((aligned(16)));   /* .bss: below 4 GiB in a non-PIE image */

int main(void)
{
    uint64_t top = (uint64_t)stack + 65536 - 16;
    if ((uint64_t)&result >= 0x80000000u || (uint64_t)stack >= 0x80000000u) {
        printf("code32: skipped (image or heap above 2 GiB)\n");
        return 0;
    }
    __asm__ volatile(
        "movq %%rsp, saved_rsp(%%rip)\n\t"
        "movq %0, %%rsp\n\t"
        "pushq $0x23\n\t"
        "leaq 1f(%%rip), %%rax\n\t"
        "pushq %%rax\n\t"
        "lretq\n\t"
        ".code32\n"
        "1:\n\t"
        "movl $0x5a00, %%eax\n\t"
        "pushl %%eax\n\t"
        "popl %%ecx\n\t"
        "addl $0x5a, %%ecx\n\t"
        "movl %%ecx, %%ss:result\n\t"
        "pushl $0x33\n\t"
        "pushl $2f\n\t"
        "lret\n\t"
        ".code64\n"
        "2:\n\t"
        "movq saved_rsp(%%rip), %%rsp\n\t"
        :
        : "r"(top)
        : "rax", "rcx", "r11", "memory");
    printf("code32: result %#x\n", result);
    return result == 0x5a5a ? 0 : 1;
}
