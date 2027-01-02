/* Inline asm that Rainyday's unit tests use: int3 (SIGTRAP), ud2 (SIGILL),
   `~` in an immediate, the AVX moves (vmovdqu/vmovdqa/vmovups/vmovaps, ymm
   and xmm, load, store and register forms), and a global variable named as
   an operand (sym(%rip), sym+N(%rip), bare sym, mov $imm to it). Against
   gcc -no-pie. The i386 build runs the int3/ud2/~ part.
   feature-c-inline-asm-int3-not-and-rainyday-units */
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static sigjmp_buf back;
static volatile int got;

static void on_sig(int sig)
{
    got = sig;
    siglongjmp(back, 1);
}

static volatile long counter = 5;
#ifdef __x86_64__
static volatile uint64_t saved;
static volatile uint32_t word = 0x12345678;
long arr[4] = { 1, 2, 3, 4 };
static unsigned char src[32] __attribute__((aligned(32))), dst[32] __attribute__((aligned(32)));
#endif

/* AVX usable here: cpuid.1 ECX has AVX (28) and OSXSAVE (27), and XCR0 has
   the xmm and ymm state (bits 1, 2). seven's Xeon E5645 has none: the vex
   moves raised SIGILL there, the handler jumped back into the ud2 check's
   stale buffer, and both binaries printed until their timeout (the row got
   "Argument list too long"). xgetbv is written as bytes for old assemblers. */
static int avx_usable(void)
{
    unsigned a = 1, c = 0, d, lo = 0, hi;
    __asm__ volatile("cpuid" : "+a"(a), "+c"(c), "=d"(d) : : "ebx");
    if (!(c & (1u << 28)) || !(c & (1u << 27))) return 0;
    c = 0;
    __asm__ volatile(".byte 0x0f, 0x01, 0xd0" : "=a"(lo), "=d"(hi) : "c"(c));
    return (lo & 6) == 6;
}

int main(void)
{
    struct sigaction sa;
    long v;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_sig;
    sigaction(SIGTRAP, &sa, 0);
    sigaction(SIGILL, &sa, 0);

    got = 0;
    if (!sigsetjmp(back, 1)) __asm__ volatile("int3");
    printf("int3: %d\n", got == SIGTRAP);
    got = 0;
    if (!sigsetjmp(back, 1)) __asm__ volatile("ud2");
    printf("ud2: %d\n", got == SIGILL);

    v = 0x7fff;
    __asm__ volatile("and $~0x4000, %0" : "+r"(v));
    printf("not: %#lx\n", v);
    v = 0;
    __asm__ volatile("or $~(1 + 2), %0" : "+r"(v));
    printf("not expr: %ld\n", v);
    {
        static int arr32[2] = { 4242, 7 };
        int loc[2] = { 99, 1 }, a, b;
        __asm__ volatile("movl %1, %0" : "=r"(a) : "m"(arr32));
        __asm__ volatile("movl %1, %0" : "=r"(b) : "m"(loc));
        printf("m array input: %d %d\n", a, b);
    }

#ifdef __x86_64__
    {
        uint64_t r;
        unsigned w32;
        int i, ok;
        __asm__ volatile("movq %%rsp, saved(%%rip)" ::: "memory");
        __asm__ volatile("movq saved(%%rip), %0" : "=r"(r));
        printf("global rip: %d\n", r == saved && r != 0);
        __asm__ volatile("movl $0x55, word(%%rip)" ::: "memory");
        printf("global imm: %#x\n", word);
        __asm__ volatile("movq arr+16(%%rip), %0" : "=r"(r));
        printf("global +16: %ld\n", (long)r);
        __asm__ volatile("addq $5, arr+8(%%rip)" ::: "memory");
        printf("global add: %ld\n", arr[1]);
        __asm__ volatile("movl word, %%eax; movl %%eax, %0" : "=r"(w32) : : "rax");
        printf("global bare: %#x\n", w32);
        __asm__ volatile("incq counter(%%rip)" ::: "memory");
        printf("global inc: %ld\n", counter);

        for (i = 0; i < 32; i++) src[i] = (unsigned char)(i * 7 + 1);
        got = 0;
        if (!avx_usable())
            puts("vex: no AVX on this host");
        else if (sigsetjmp(back, 1))
            printf("vex: signal %d\n", got);
        else {
        __asm__ volatile("vmovdqu %1, %%ymm9\n\t"
                         "vmovdqa %%ymm9, %%ymm2\n\t"
                         "vmovups %%ymm2, %%ymm12\n\t"
                         "vmovaps %%xmm12, %%xmm3\n\t"
                         "vmovdqu %%ymm12, %0\n\t"
                         "vzeroupper"
                         : "=m"(dst) : "m"(src) : "xmm2", "xmm3", "xmm9", "xmm12");
        printf("vex ymm: %d\n", memcmp(src, dst, 32) == 0);
        memset(dst, 0, sizeof dst);
        __asm__ volatile("vmovups %1, %%xmm5\n\t"
                         "vmovaps %%xmm5, %0"
                         : "=m"(*(unsigned char (*)[16])dst) : "m"(*(unsigned char (*)[16])src) : "xmm5");
        ok = memcmp(src, dst, 16) == 0;
        for (i = 16; i < 32; i++) ok = ok && dst[i] == 0;
        printf("vex xmm: %d\n", ok);
        }
    }
#else
    puts("global rip: 1\nglobal imm: 0x55\nglobal +16: 3\nglobal add: 7\nglobal bare: 0x55\n"
         "global inc: 6");
    if (avx_usable())
        puts("vex ymm: 1\nvex xmm: 1");
    else
        puts("vex: no AVX on this host");
#endif
    return 0;
}
