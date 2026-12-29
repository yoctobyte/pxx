/* An inline-asm memory operand naming a global (`%a` of "i"(&var.field),
   or `sym(%rip)`) becomes rip-relative in an x86-64 object, as gcc writes
   it, whatever immediate follows it: testb/testl (F6/F7 /0), andb/orb
   (80), shifts by an imm8 (C0/C1) and bt (0F BA). F6/F7 were left
   absolute (R_X86_64_32S): Linux's _static_cpu_has in
   arch/x86/boot/startup, which runs at its physical address, faulted.
   The program checks each read and write lands on the right byte; the
   Makefile row also counts the object's absolute relocations (0).
   bug-c-inline-asm-test-of-a-global-stays-absolute */
#include <stdio.h>

struct caps { unsigned int words[4]; unsigned char flags[8]; } cpu = { { 1, 2, 0x10, 8 }, { 0, 1, 0, 4 } };

static int test_byte(void)
{
    int hit = 0;
    asm volatile("testb $4, %a1\n\tjz 1f\n\tmovl $1, %0\n1:" : "+r"(hit) : "i"(&cpu.flags[3]));
    return hit;
}

static int test_word(void)
{
    int hit = 0;
    asm volatile("testl $0x10, %a1\n\tjz 1f\n\tmovl $1, %0\n1:" : "+r"(hit) : "i"(&cpu.words[2]));
    return hit;
}

static int bt_bit(void)
{
    int hit = 0;
    asm volatile("btl $3, %a1\n\tjnc 1f\n\tmovl $1, %0\n1:" : "+r"(hit) : "i"(&cpu.words[3]));
    return hit;
}

int main(void)
{
    asm volatile("orb $0x20, %a0" : : "i"(&cpu.flags[1]) : "memory");
    asm volatile("shll $2, %a0" : : "i"(&cpu.words[1]) : "memory");
    printf("%d %d %d %d %u %u %u\n", test_byte(), test_word(), bt_bit(), cpu.flags[1],
           cpu.words[1], cpu.words[0], cpu.flags[2]);
    return 0;
}
