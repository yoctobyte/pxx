/* arch/x86/kernel/static_call.c's __static_call_return: file-scope asm with
   `.balign 16, 0x90` before a global label. The label is 16-aligned, and
   --dce, which then drops bodies in multiples of 16, leaves a dropped body's
   tail as int3 with its calls dead (the closure check named one of them). */
#include <stdio.h>
#include <stdint.h>
extern void sret(void);
extern void sret2(void);
static int f(int x) { return x * 3; }
asm (".global sret\n\t"
     ".type sret, @function\n\t"
     ".balign 16, 0x90\n\t"
     "sret:\n\t"
     "ret; int3\n\t"
     ".size sret, . - sret \n\t"
     ".global sret2\n\t"
     ".balign 32\n\t"
     "sret2:\n\t"
     "ret; int3\n\t");
static int unused_printer(const char *s) { printf("%s\n", s); return 1; }
int g(int x) { sret(); sret2(); return f(x) + 1; }
int main(void)
{
    printf("%d %d %d\n", g(4), (int)((uintptr_t)sret % 16), (int)((uintptr_t)sret2 % 32));
    return 0;
}
