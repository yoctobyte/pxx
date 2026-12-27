/* Two things arch/x86/kernel/alternative.c needs (boot attempt 18):
   - a label in a function's inline asm that C takes the address of, through
     an `extern void int3_selftest_ip(void)`, is a symbol at that code, even
     when another asm template follows it in the function (BUG_ON after the
     label); the later template reset the label table before the label's
     bytes went out, and the symbol stayed undefined;
   - a call to a function that does nothing (an empty body, or only an `if`
     on a constant 0) is no call: apply_retpolines(__retpoline_sites, ...)
     is `{ }` without CONFIG_MITIGATION_RETPOLINE, and the linker script
     defines __retpoline_sites only with it. missing_sites and missing_end
     are defined nowhere: this links only if those calls go. An argument
     with a side effect is still evaluated.
   main prints whether the label is at the asm (the movl opcode, maybe after
   a REX prefix), the value it stored, and the
   counter the impure argument bumped. */
#include <stdio.h>

extern void sel_ip(void);
extern int missing_sites[], missing_end[];

static int calls;

void apply_nothing(int *start, int *end) { }
static void apply_cfi(int *a, int *b, int flag)
{
    if (0 && flag)
        printf("never\n");
}
static int *bump(void) { calls++; return 0; }

static void __attribute__((noinline)) selftest(int *v)
{
    asm volatile("sel_ip:\n\t"
                 "movl $1, (%0)\n\t" : : "r" (v) : "memory");
    if (*v != 1)
        asm volatile("ud2");
}

int main(void)
{
    int v = 0;
    unsigned char *p = (unsigned char *)&sel_ip;
    apply_nothing(missing_sites, missing_end);
    apply_cfi(missing_sites, missing_end, 1);
    apply_nothing(bump(), 0);
    selftest(&v);
    printf("%d %d %d\n", p[0] == 0xc7 || p[1] == 0xc7, v, calls);
    return 0;
}
