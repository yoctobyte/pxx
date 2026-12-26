/* File-scope asm that only puts data into another section -- the shape of
   Linux's EXPORT_SYMBOL: `.section`, one label, .asciz/.ascii strings,
   .balign, .quad of a function or a variable, .byte/.short/.long numbers,
   .previous -- and the PREL32 initcalls' `.long fn - .`. The bytes and the R_X86_64_64s land in that section; the
   linker's __start_/__stop_ walk it at run time. Compared with gcc.
   goal-compile-linux-tinyconfig */
#include <stdio.h>
#include <string.h>
int pxx_fn(int x) { return x * 3; }
int pxx_var = 41;
#define EXPORT(sym, lic)                                                     \
    __asm__(".section \"pxx_exports\",\"a\" ; __export_" #sym ": ; "        \
            ".asciz \"" lic "\" ; .ascii \"\" \"\\0\" ; .balign 8 ; "      \
            ".quad " #sym " ; .previous")
EXPORT(pxx_fn, "GPL");
EXPORT(pxx_var, "");
__asm__(".pushsection pxx_numbers,\"a\"\n"
        "\t.balign 4\n"
        "numbers_start:\n"
        "\t.byte 1, 2, 0x7f\n\t.byte -1\n\t.short 1000\n\t.2byte 7\n\t.long 123456, -2\n"
        "\t.quad 0x1122334455667788\n"
        "\t.popsection");
/* Linux's PREL32 initcalls: `.long fn - .`, an R_X86_64_PC32 */
static __attribute__((used)) int init_a(void) { return 7; }
int init_b(void) { return 8; }
__asm__(".section \"pxx_initcalls\", \"a\"\n__initcall_a:\n.long init_a - .\n.previous");
__asm__(".section pxx_initcalls,\"a\" ; __initcall_b: ; .long init_b-. ; .previous");
extern int __start_pxx_initcalls[], __stop_pxx_initcalls[];
extern char __start_pxx_exports[], __stop_pxx_exports[];
extern unsigned char __start_pxx_numbers[], __stop_pxx_numbers[];
int main(void)
{
    char *p = __start_pxx_exports;
    int i;
    while (p < __stop_pxx_exports) {
        size_t l = strlen(p);
        void **slot;
        printf("license '%s'", p);
        p += l + 1;
        p += strlen(p) + 1;
        p = (char *)(((unsigned long)p + 7) & ~7UL);
        slot = (void **)p;
        if (*slot == (void *)pxx_fn) printf(" -> pxx_fn(5) = %d\n", pxx_fn(5));
        else if (*slot == (void *)&pxx_var) printf(" -> pxx_var = %d\n", pxx_var);
        else printf(" -> ?\n");
        p += 8;
    }
    for (int *e = __start_pxx_initcalls; e < __stop_pxx_initcalls; e++) {
        int (*fn)(void) = (int (*)(void))((char *)e + *e);
        printf("initcall %d\n", fn());
    }
    printf("%d bytes:", (int)(__stop_pxx_numbers - __start_pxx_numbers));
    for (i = 0; i < __stop_pxx_numbers - __start_pxx_numbers; i++) printf(" %02x", __start_pxx_numbers[i]);
    printf("\n");
    return 0;
}
