/* Two integer literals are a literal, wrapped to the operator's type, as
   gcc folds them; a test of them is then a constant that `?:`, `!` and
   __builtin_constant_p can see. Linux's static_cpu_has(X86_FEATURE_FPU) is
   `__builtin_constant_p(cpu_has(bit)) ? cpu_has(bit) : _static_cpu_has(bit)`
   over REQUIRED_MASK_BIT_SET, a ternary of `(bit) >> 5 == N` arms ANDed with
   `1U << ((bit) & 31)`: a constant 1 for a required feature, so the
   software-FPU arm (arch/x86/kernel/fpu/signal.c's call to
   fpregs_soft_get, not built on x86-64) is dead. missing_soft is defined
   nowhere: this links only if that arm goes. The values check the folds at
   the edges of 32-bit and 64-bit, signed and unsigned arithmetic, against
   what gcc computes. */
#include <stdio.h>

extern int missing_soft(void);
extern int test_cap(int bit);

#define REQUIRED_MASK_BIT_SET(bit) \
    ((((bit) >> 5) == 0 ? 0x0700a169U : ((bit) >> 5) == 1 ? 0x20000000U : 0) & (1U << ((bit) & 31)))
#define cpu_has(bit) (__builtin_constant_p(bit) && REQUIRED_MASK_BIT_SET(bit) ? 1 : test_cap(bit))
#define static_cpu_has(bit) (__builtin_constant_p(cpu_has(bit)) ? cpu_has(bit) : test_cap(bit))
#define FEATURE_FPU (0 * 32 + 0)

int test_cap(int bit) { return bit == 77; }

static int save_frame(void)
{
    if (!static_cpu_has(FEATURE_FPU))
        return missing_soft();
    return 4;
}

int main(void)
{
    unsigned u1 = 0U - 1;
    unsigned u2 = 0x80000000U << 1;
    int s1 = 0x7fffffff + 0 * 1;
    long long l1 = 1LL << 40;
    unsigned long long ul = 0xffffffffffffffffULL >> 4;
    int sh = (1 << 31) >> 31;
    unsigned sr = 0x80000000U >> 31;
    int dv = 17 / 5, md = 17 % 5;
    int neg = -7 / 2;
    int x = 3 ^ 5 | 8 & 12;
    printf("%d %u %u %d %lld %llx %d %u %d %d %d %d %d %d\n",
           save_frame(), u1, u2, s1, l1, ul, sh, sr, dv, md, neg, x,
           __builtin_constant_p(7 * 6), static_cpu_has(77));
    return 0;
}
