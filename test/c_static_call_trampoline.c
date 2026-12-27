/* Linux static_call trampolines: file-scope asm in .static_call.text
   ("ax", kept in .text as a function section attribute is), with
   .byte 0xe9; .long f - (. + 4) as an exact 5-byte jmp (PLT32 to an
   import), .byte data, .align 4 before the label, and objtool .discard
   sections dropped. The kernel checks the ud1 at +5. ext_answer is in
   c_static_call_trampoline_ext.c, built by gcc. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
#include <string.h>
#define __stringify_1(x) #x
#define __stringify(x) __stringify_1(x)
#define TRAMP_STR(name) "__SCT__" #name
#define ANNOTATE_NOENDBR "911:\n\t.pushsection .discard.annotate_insn,\"M\",@progbits,8\n\t.long 911b - .\n\t.long 1\n\t.popsection\n\t"
#define __TRAMP(name, insns) \
    asm(".pushsection .static_call.text, \"ax\"\t\t\n" \
        ".align 4\t\t\n" \
        ".globl " TRAMP_STR(name) "\t\t\n" \
        TRAMP_STR(name) ":\t\t\n" \
        ANNOTATE_NOENDBR \
        insns "\t\t\n" \
        ".byte 0x0f, 0xb9, 0xcc\t\t\n" \
        ".type " TRAMP_STR(name) ", @function\t\n" \
        ".size " TRAMP_STR(name) ", . - " TRAMP_STR(name) " \n" \
        ".popsection\t\t\n")
#define TRAMP(name, func) __TRAMP(name, ".byte 0xe9; .long " #func " - (. + 4)")
#define NULL_TRAMP(name) __TRAMP(name, "ret; int3; nop; nop; nop")
int ext_answer(int x);
static __attribute__((used, noinline)) int loc_answer(int x) { return x * 3; }
extern int __SCT__ext(int);
extern int __SCT__loc(int);
extern void __SCT__nul(void);
TRAMP(ext, ext_answer);
TRAMP(loc, loc_answer);
NULL_TRAMP(nul);
int main(void)
{
    const unsigned char *t[3] = { (const unsigned char *)__SCT__ext, (const unsigned char *)__SCT__loc, (const unsigned char *)__SCT__nul };
    int i;
    for (i = 0; i < 3; i++)
        printf("tramp%d op=%02x ud1-at-5=%d aligned=%d\n", i, t[i][0], memcmp(t[i] + 5, "\x0f\xb9\xcc", 3) == 0, ((unsigned long)t[i] & 3) == 0);
    __SCT__nul();
    printf("%d %d\n", __SCT__ext(5), __SCT__loc(5));
    return 0;
}
