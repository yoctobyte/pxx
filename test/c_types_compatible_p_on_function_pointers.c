/* __builtin_types_compatible_p on function pointer types keys by the
   signature (return and parameter kinds). The written `void (*)(struct
   pt_regs *)` keyed as its last parameter's `struct pt_regs *`, so Linux's
   DEFINE_IDTENTRY_SYSVEC check against typeof(&__sysvec_x) failed, and
   distinct signatures compared equal.
   bug-c-types-compatible-p-does-not-tell-function-pointer-types-apart */
#include <stdio.h>
struct pt_regs { long ax; };
typedef unsigned int u32;
typedef int (*initcall_t)(void);
static void __sysvec_x(struct pt_regs *regs);
static void __irqf(struct pt_regs *regs, u32 vector);
static long two(long a, int b) { return a * b; }
static int none(void) { return 3; }
_Static_assert(!__builtin_types_compatible_p(initcall_t, __typeof__(&two)), "differs");
_Static_assert(__builtin_types_compatible_p(initcall_t, __typeof__(&none)), "same");
_Static_assert(__builtin_types_compatible_p(typeof(&__sysvec_x), void (*)(struct pt_regs *)), "sysvec");
void f(struct pt_regs *regs, u32 vector)
{
    printf("%d %d %d %d %u\n", __builtin_types_compatible_p(typeof(regs), struct pt_regs *),
           __builtin_types_compatible_p(typeof(&__sysvec_x), void (*)(struct pt_regs *)),
           __builtin_types_compatible_p(typeof(&__irqf), void (*)(struct pt_regs *, u32)),
           __builtin_types_compatible_p(typeof(&__irqf), void (*)(struct pt_regs *)), vector);
}
static void __sysvec_x(struct pt_regs *regs) { (void)regs; }
static void __irqf(struct pt_regs *regs, u32 vector) { (void)regs; (void)vector; }
int main(void)
{
    struct pt_regs r;
    f(&r, 3); __sysvec_x(&r); __irqf(&r, 1);
    printf("%d %d %d %d\n", __builtin_types_compatible_p(int (*)(void), long (*)(long, int)),
           __builtin_types_compatible_p(initcall_t, typeof(&none)),
           __builtin_types_compatible_p(long (*)(long, int), typeof(&two)), (int)two(2, 3) + none());
    return 0;
}
