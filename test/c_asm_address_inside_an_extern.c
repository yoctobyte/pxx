/* An inline asm operand `"i"(&var.field[N])` used as `%a` names an address
   INSIDE an extern variable: the relocation is against the variable's own
   symbol, with the offset as addend, and the `b` suffix makes it a byte
   test. This is Linux's _static_cpu_has fallback,
   `testb %[bitnum], %a[cap_byte]` with
   cap_byte = &((const char *)boot_cpu_data.x86_capability)[bit >> 3].
   It was relocated against this object's own .bss (the import starts at
   another offset, and nothing but the asm referenced it), and encoded as
   testl. In the kernel, pgtable_l5_enabled() then read a private zero and
   the vmemmap page-table walk went wrong (boot attempt 21).
   Built with --emit-obj and linked by gcc against
   c_asm_address_inside_an_extern_def.c, which defines bcd. */
#include <stdio.h>

struct cpuinfo { int a; long b; unsigned cap[24]; };
extern struct cpuinfo bcd;

static inline __attribute__((always_inline)) int has(unsigned short bit)
{
    asm goto("testb %[bitnum], %a[cap_byte]\n\tjnz %l[t_yes]\n\tjmp %l[t_no]"
             : : [bitnum] "i" (1 << (bit & 7)),
                 [cap_byte] "i" (&((const char *)bcd.cap)[bit >> 3])
             : : t_yes, t_no);
    return 2;
t_yes:
    return 1;
t_no:
    return 0;
}

int main(void)
{
    printf("%d %d %d %d\n", has(528), has(529), has(3), has(12));
    return 0;
}
