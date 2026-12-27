/* A function with an over-aligned local starts with a stub that aligns the
   stack and calls the body right after it (CEmitFrameAlignStub). One
   symbol over both is a call inside a function: objtool refuses it,
   "unannotated intra-function call" (Linux's x86_pmu_handle_irq with its
   cacheline-aligned perf_sample_data). The body is a local function of its
   own, sum.pxx_body, and sum's symbol covers the stub. The row reads the
   two symbols' types and sizes, and runs the program: the local is still
   64-aligned and the sum right. */
#include <stdio.h>
#include <stdint.h>

struct line { int v[16]; } __attribute__((aligned(64)));

__attribute__((noinline)) int sum(int n)
{
    struct line l;
    int i, s = 0;
    for (i = 0; i < 16; i++) l.v[i] = i * n;
    for (i = 0; i < 16; i++) s += l.v[i];
    return s + (int)((uintptr_t)&l % 64);
}

int main(void)
{
    printf("%d\n", sum(2));
    return 0;
}
