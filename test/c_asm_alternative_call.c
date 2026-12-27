/* alternative_call: `call %c[old]` of an "i"(fn) operand, in the code
   and in a replacement section -- the external one as the 6-byte call the
   object writer spells, a local one as E8, and the replacement's call a
   PC32 to its function. Linux's clear_page (alternative_call_2). The
   functions it calls are in c_asm_alternative_call_ext.c, built by gcc.
   Compared with gcc -fno-pie. goal-compile-linux-tinyconfig */
#include <stdio.h>
struct alt { int instr, repl; unsigned ft; unsigned char instrlen, replen; } __attribute__((packed));
extern struct alt __start_pxx_alt2[], __stop_pxx_alt2[];
void ext_orig(long *p);
void ext_new(long *p);
static __attribute__((noinline, used)) void loc_fn(long *p) { *p += 100; }
#define ALT(oldi, newi, ft)                                                    \
    "771:\n\t" oldi "\n772:\n"                                                 \
    ".skip -(((775f-774f)-(772b-771b)) > 0) * ((775f-774f)-(772b-771b)),0x90\n" \
    "773:\n"                                                                   \
    ".pushsection pxx_alt2,\"a\"\n"                                            \
    " .long 771b - .\n .long 774f - .\n .4byte " #ft "\n"                      \
    " .byte 773b-771b\n .byte 775f-774f\n"                                     \
    ".popsection\n"                                                            \
    ".pushsection pxx_altr2, \"ax\"\n"                                         \
    "774:\n\t" newi "\n775:\n"                                                 \
    ".popsection\n"
static __attribute__((noinline)) void c1(long *p)
{
    __asm__ volatile(ALT("call %c[old]", "call %c[new]", 5) : "+D"(p) : [old] "i"(ext_orig), [new] "i"(ext_new)
                     : "rax", "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11", "memory", "cc");
}
static __attribute__((noinline)) void c2(long *p)
{
    __asm__ volatile(ALT("call %P[old]", "call %P[new]", 6) : "+D"(p) : [old] "i"(loc_fn), [new] "i"(ext_new)
                     : "rax", "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11", "memory", "cc");
}
/* `call NAME` by name, as __arch_hweight64 and copy_user_generic write it */
static __attribute__((noinline)) void c3(long *p)
{
    __asm__ volatile(ALT("call ext_orig", "call ext_new", 8) : "+D"(p) :
                     : "rax", "rcx", "rdx", "rsi", "r8", "r9", "r10", "r11", "memory", "cc");
}
int main(void)
{
    long v = 1; struct alt *a;
    c1(&v); c2(&v); c3(&v);
    printf("v=%ld\n", v);
    for (a = __start_pxx_alt2; a < __stop_pxx_alt2; a++) {
        unsigned char *n = (unsigned char *)&a->repl + a->repl;
        int rel; __builtin_memcpy(&rel, n + 1, 4);
        printf("ft=%u instrlen=%d replen=%d new-calls-ext_new=%d\n", a->ft, a->instrlen >= 5, a->replen,
               n[0] == 0xe8 && (void *)(n + 5 + rel) == (void *)ext_new);
    }
    return 0;
}
