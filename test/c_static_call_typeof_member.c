/* Linux's static_call: DECLARE_STATIC_CALL writes
   extern typeof(*apic->read) __SCT__apic_call_read; -- a FUNCTION declared
   through the typeof of a dereferenced member function pointer -- and
   static_call(name)(args) calls through ({ ...; &__SCT__name; }). Also
   (&f)(x), (*f)(x) and an asm("%rdx") register variable. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
struct apic { unsigned (*read)(unsigned reg); void (*write)(unsigned reg, unsigned v); };
extern struct apic *apic;
extern typeof(*apic->read) tramp_read;
extern typeof(*apic->write) tramp_write;
#define raw_call(name) ((typeof(&tramp_##name))(&tramp_##name))
#define sc(name) ({ (void)0; raw_call(name); })
static unsigned my_read(unsigned reg) { return reg * 2; }
unsigned tramp_read(unsigned reg) { return my_read(reg) + 1; }
void tramp_write(unsigned reg, unsigned v) { printf("w %u %u\n", reg, v); }
struct apic a0 = { my_read, 0 }; struct apic *apic = &a0;
/* a trampoline only file-scope asm defines (DEFINE_STATIC_CALL), called
   before its redeclaration at the end of the file */
extern typeof(*apic->read) tramp_asm;
asm(".text\n.globl tramp_asm\ntramp_asm:\n\tleal 5(%rdi), %eax\n\tret\n");
static unsigned via_asm(unsigned x) { return (&tramp_asm)(x) + sc(asm)(x); }
/* DEFINE_STATIC_CALL_NULL(name, name_t): typeof of a function TYPEDEF,
   both spellings of it */
typedef void (reset_t)(void);
typedef void reset2_t(void);
extern typeof(reset_t) tramp_reset;
extern typeof(reset2_t) tramp_reset2;
void tramp_reset(void) { puts("reset"); }
void tramp_reset2(void) { puts("reset2"); }
/* a typedef with a PARAMETER named like a variable: typeof(node) of the
   variable is still the variable's type (rb_entry_safe) */
typedef int cmp_t(long *node, long *parent);
static long through_typeof(long *node) { typeof(node) p = node; return *p + 1; }
static unsigned plain(unsigned x) { return x + 1; }
/* a MEMBER `struct apic regs;` is no declaration of a parameter regs:
   typeof(regs) stays the parameter's type (x86_perf_regs, irq_work.c) */
typedef struct apic apic_t;
struct wrap { apic_t regs; long tail; };
static int via_regs(struct apic *regs)
{
    _Static_assert(__builtin_types_compatible_p(typeof(regs), struct apic *), "regs");
    typeof(regs) q = regs;
    return q == regs;
}
/* get_user's `register ... asm("%"_ASM_DX)`: gcc takes the register with its % */
static __attribute__((noinline)) unsigned long in_rdx(unsigned long x)
{
    register unsigned long v asm("%rdx") = x;
    asm("addq $1, %0" : "+r"(v));
    return v;
}
int main(void)
{
    printf("%u %u %lu\n", (&plain)(4), (*plain)(5), in_rdx(9));
    printf("asm %u\n", via_asm(10));
    printf("regs %d %d\n", via_regs(apic), (int)sizeof(struct wrap));
    sc(reset)();
    { long v = 6; printf("%ld\n", through_typeof(&v)); }
    (&tramp_reset2)();
    unsigned r = sc(read)(20);
    sc(write)(3, r);
    printf("%u\n", r);
    return 0;
}
/* DEFINE_STATIC_CALL's export redeclares the trampoline after its uses:
   `extern typeof(tramp) tramp;` -- still the function (apic/init.c) */
extern typeof(tramp_read) tramp_read;
extern typeof(tramp_write) tramp_write;
extern typeof(tramp_asm) tramp_asm;
