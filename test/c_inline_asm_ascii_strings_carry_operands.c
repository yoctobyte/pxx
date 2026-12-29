/* .ascii, .asciz and .string in GNU inline asm: the characters go out as
   bytes, and %N inside the text is the operand as gcc prints it ($N for a
   constant, N bare with %cN, %% a percent sign). Linux's asm-offsets.c
   writes each DEFINE() as such a string, and kbuild reads them back.
   Each string is jumped over and its address taken, so the program can
   print what the assembler put there. */
#include <stdio.h>

struct pair { int a; long b; };

static const char *rec(void)
{
    const char *p;
    asm volatile("lea 2f(%%rip), %0\n\tjmp 1f\n2:\t.asciz \"->size %1 total\"\n1:"
                 : "=r"(p) : "i"(sizeof(struct pair)));
    return p;
}

static const char *bare(void)
{
    const char *p;
    asm volatile("lea 2f(%%rip), %0\n\tjmp 1f\n2:\t.ascii \"off=%c1 \", \"pct=%%\\n\"\n\t.byte 0\n1:"
                 : "=r"(p) : "i"(__builtin_offsetof(struct pair, b)));
    return p;
}

static const char *esc(void)
{
    const char *p;
    asm volatile("lea 2f(%%rip), %0\n\tjmp 1f\n2:\t.string \"q\\\"t\\101\\tz\"\n1:" : "=r"(p));
    return p;
}

int main(void)
{
    printf("[%s]\n", rec());
    printf("[%s]", bare());
    printf("[%s]\n", esc());
    return 0;
}
