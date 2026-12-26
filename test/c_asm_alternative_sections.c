/* Inline asm that writes other sections: the shape of Linux's ALTERNATIVE
   (arch/x86/include/asm/alternative.h) -- the old instruction, .skip
   padding computed from label differences across sections, an entry
   pushed into a table section (`.long 771b - .`, `.byte 773b-771b`), and
   the replacement code pushed into a section of its own -- and of
   _ASM_EXTABLE (`.long (1b) - .`). C-identifier section names, so the
   program walks its own entries through __start_/__stop_: each must point
   into its own function, the old code padded to the replacement's length
   with 0x90, the replacement in its section. Registers differ from gcc's,
   so the facts are printed, not the bytes. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
struct alt { int instr, repl; unsigned ft; unsigned char instrlen, replen; } __attribute__((packed));
struct ext { int from, to, type; };
#define ALT(oldi, newi, ft)                                                    \
    "771:\n\t" oldi "\n772:\n"                                                 \
    ".skip -(((775f-774f)-(772b-771b)) > 0) * ((775f-774f)-(772b-771b)),0x90\n" \
    "773:\n"                                                                   \
    ".pushsection pxx_alt,\"a\"\n"                                             \
    " .long 771b - .\n .long 774f - .\n .4byte " #ft "\n"                      \
    " .byte 773b-771b\n .byte 775f-774f\n"                                     \
    ".popsection\n"                                                            \
    ".pushsection pxx_altr, \"ax\"\n"                                          \
    "774:\n\t" newi "\n775:\n"                                                 \
    ".popsection\n"
extern struct alt __start_pxx_alt[], __stop_pxx_alt[];
extern struct ext __start_pxx_ext[], __stop_pxx_ext[];
static __attribute__((noinline)) int f1(int x) { int r; __asm__ volatile(ALT("movl %1, %0", "leal 1(%1), %0", (3*32+16)) : "=r"(r) : "r"(x)); return r; }
static __attribute__((noinline)) long f2(long x) { __asm__ volatile(ALT("nop", "imulq $3, %0, %0", 7) : "+r"(x)); return x; }
static __attribute__((noinline)) void f4(void) { __asm__ volatile(ALT("nop; nop", "", 9)); }
/* never called, so never emitted -- by gcc either: its feature name is
   not a macro here (segment.h's vdso_read_cpunode without cpufeatures.h) */
static inline void unused_helper(void) { __asm__ volatile(ALT("nop", "pause", FEATURE_NOT_DEFINED_HERE)); }
static __attribute__((noinline)) int f3(int *p)
{
    int v;
    __asm__ volatile("1: movl (%1), %0\n2:\n"
                     ".pushsection pxx_ext,\"a\"\n .balign 4\n .long (1b) - .\n .long (2b) - .\n .long 5 | (2 << 8)\n.popsection"
                     : "=r"(v) : "r"(p));
    return v;
}
static int inside(const void *p, const void *fn) { return (const char *)p >= (const char *)fn && (const char *)p < (const char *)fn + 256; }
static int tailnops(const unsigned char *p, int n) { int k = 0; while (k < n && p[n - 1 - k] == 0x90) k++; return k; }
int main(void)
{
    struct alt *a; struct ext *e; int k = 41;
    f4();
    printf("%d %ld %d\n", f1(5), f2(7), f3(&k));
    for (a = __start_pxx_alt; a < __stop_pxx_alt; a++) {
        const unsigned char *o = (unsigned char *)&a->instr + a->instr;
        const unsigned char *n = (unsigned char *)&a->repl + a->repl;
        const void *fn = a->ft == 7 ? (void *)f2 : a->ft == 9 ? (void *)f4 : (void *)f1;
        printf("ft=%u in-own-function=%d padded=%d new-not-nops=%d\n", a->ft, inside(o, fn),
               a->ft == 9 ? a->instrlen == 2 && a->replen == 0
                          : a->instrlen == a->replen && (a->ft != 7 || tailnops(o, a->instrlen) == a->instrlen),
               tailnops(n, a->replen) == 0);
    }
    for (e = __start_pxx_ext; e < __stop_pxx_ext; e++)
        printf("type=%x in-own-function=%d len>0=%d\n", e->type, inside((char *)&e->from + e->from, (void *)f3),
               ((char *)&e->to + e->to) - ((char *)&e->from + e->from) > 0);
    return 0;
}
