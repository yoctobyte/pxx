/* The token-indexed attribute marks (ms_abi, used, regparm) move with a
   token splice. A specialised copy inserted early (the "i"-parameter
   function below gets one per constant argument) shifted every later
   token, and an ms_abi mark from an EFI-style struct member landed on the
   next function: Linux's arch/x86/mm/ioremap.c refused "a direct call to
   ms_abi function kmsg_dump_desc". */
#include <stdio.h>
static inline __attribute__((always_inline)) int addk(int x, const int n)
{
    __asm__("addl %1,%0" : "+r"(x) : "i"(n));
    return x;
}
static int early(int v) { return addk(v, 3) + addk(v, 4); }
struct fw_ops {
    long (__attribute__((ms_abi)) *get_time)(void *tm, void *cap);
    long (__attribute__((ms_abi)) *set_time)(void *tm);
};
static void after_member(int r, const char *d) { (void)d; printf("after %d\n", r); }
static void after_member2(int r) { printf("after2 %d\n", r); }
int main(void)
{
    struct fw_ops ops = { 0, 0 };
    after_member(early(1), 0);
    after_member2(ops.get_time == 0);
    return 0;
}
