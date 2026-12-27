/* Linux exception-table entries: DEFINE_EXTABLE_TYPE_REG gas macro
   (the register number of an operand), "2: " .pushsection on one line
   (msr.h), and in unused helpers a label address as an immediate and a
   branch into another section, refused only in a kept body. Compared
   with gcc. goal-compile-linux-tinyconfig */
#include <stdio.h>
#define DEFINE_EXTABLE_TYPE_REG \
	".macro extable_type_reg type:req reg:req\n" \
	".set .Lfound, 0\n" \
	".set .Lregnr, 0\n" \
	".irp rs,rax,rcx,rdx,rbx,rsp,rbp,rsi,rdi,r8,r9,r10,r11,r12,r13,r14,r15\n" \
	".ifc \\reg, %%\\rs\n" \
	".set .Lfound, .Lfound+1\n" \
	".long \\type + (.Lregnr << 8)\n" \
	".endif\n" \
	".set .Lregnr, .Lregnr+1\n" \
	".endr\n" \
	".set .Lregnr, 0\n" \
	".irp rs,eax,ecx,edx,ebx,esp,ebp,esi,edi,r8d,r9d,r10d,r11d,r12d,r13d,r14d,r15d\n" \
	".ifc \\reg, %%\\rs\n" \
	".set .Lfound, .Lfound+1\n" \
	".long \\type + (.Lregnr << 8)\n" \
	".endif\n" \
	".set .Lregnr, .Lregnr+1\n" \
	".endr\n" \
	".if (.Lfound != 1)\n" \
	".error \"extable_type_reg: bad register argument\"\n" \
	".endif\n" \
	".endm\n"
#define EXTABLE_REG(from, to, type, reg) \
	" .pushsection \"pxx_ex\",\"a\"\n" \
	" .balign 4\n" \
	" .long (" #from ") - .\n" \
	" .long (" #to ") - .\n" \
	DEFINE_EXTABLE_TYPE_REG \
	"extable_type_reg reg=" #reg ", type=" #type " \n" \
	".purgem extable_type_reg\n" \
	" .popsection\n"
struct ex { int from, to, data; };
extern struct ex __start_pxx_ex[], __stop_pxx_ex[];
static __attribute__((noinline)) int rd(int x)
{
    int err = x;
    /* "2: " then the section on the same line, as msr.h writes it */
    asm volatile("1: addl $1, %[err]\n2: " EXTABLE_REG(1b, 2b, 17, %[err]) : [err] "+d"(err));
    return err;
}
static __attribute__((noinline)) long rq(long x)
{
    asm volatile("1: addq $2, %0\n2: " EXTABLE_REG(1b, 2b, 3, %0) : "+r"(x) : : "rax", "rcx", "rdx", "rbx", "rsi", "rdi", "r8", "r9", "r10");
    return x;
}
/* never called, so never emitted -- by gcc either: a label's address as an
   immediate (sync_core.h's iret_to_self) and a branch into another code
   section (cpufeature.h's _static_cpu_has) */
static inline void unused_push_label(void) { asm volatile("pushq $1f\n\tpopq %%rax\n1:" : : : "rax"); }
static inline void unused_cross_section(void)
{
    asm volatile("jmp 6f\n7:\n.pushsection .pxx_aux,\"ax\"\n6: jmp 7b\n.popsection\n");
}
/* runtime_const_ptr: `.long 1b - %c2 - .` names the imm64 of the mov,
   %c2 bytes before the label, for the kernel to patch at boot */
extern int __start_pxx_rc[], __stop_pxx_rc[];
static __attribute__((noinline)) unsigned long rc(void)
{
    unsigned long r;
    asm("mov %1,%0\n1:\n.pushsection pxx_rc,\"a\"\n\t.long 1b - %c2 - .\n.popsection"
        : "=r"(r) : "i"((unsigned long)0x0123456789abcdefull), "i"(sizeof(long)));
    return r;
}
int main(void)
{
    struct ex *e;
    int *q;
    printf("rc=%lx\n", rc());
    for (q = __start_pxx_rc; q < __stop_pxx_rc; q++) {
        unsigned long imm;
        __builtin_memcpy(&imm, (const char *)q + *q, 8);
        printf("rc-entry-names-imm64=%d\n", imm == 0x0123456789abcdefull);
    }
    printf("%d %ld\n", rd(41), rq(40));
    for (e = __start_pxx_ex; e < __stop_pxx_ex; e++) {
        const unsigned char *f = (const unsigned char *)&e->from + e->from;
        const unsigned char *t = (const unsigned char *)&e->to + e->to;
        /* rd pins %edx (2); rq's register is the compiler's choice. The
           length is the encoder's (gas writes addl $1 with an imm8) */
        printf("type=%d reg=%d len>0=%d\n", e->data & 0xff,
               (e->data & 0xff) == 17 ? e->data >> 8 : (e->data >> 8) < 16, t > f);
    }
    return 0;
}
