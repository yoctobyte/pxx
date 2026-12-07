/* An asm label past a rip-relative global operand. The buffered operand is
   one byte longer than the rip-relative form that is emitted, and the labels
   were measured on the buffered one, so every label displacement that crossed
   it pointed one byte late. Forward call, forward jmp, backward jne and
   label(%rip), at file scope and in a statement. Output is gcc's.
   bug-c-an-asm-label-past-a-rip-relative-global-lands-one-byte-late */
#include <stdio.h>

long g = 41;
long h;

long probe(void);    /* returns the address `call 2f` pushed: the mov after it */
long skipper(void);  /* jumps over a store to h */
long looper(void);   /* counts down from g with a backward branch */

__asm__(".text\n"
        ".globl probe\n"
        "probe:\n"
        "  call 2f\n"
        "  mov g(%rip), %rax\n"
        "2:\n"
        "  pop %rax\n"
        "  ret\n"
        ".globl skipper\n"
        "skipper:\n"
        "  mov $1, %eax\n"
        "  jmp 3f\n"
        "  mov %rcx, h(%rip)\n"
        "  mov $2, %eax\n"
        "3:\n"
        "  add $10, %eax\n"
        "  ret\n"
        ".globl looper\n"
        "looper:\n"
        "  xor %eax, %eax\n"
        "  mov g(%rip), %rcx\n"
        "1:\n"
        "  add $1, %rax\n"
        "  mov %rcx, h(%rip)\n"
        "  sub $1, %rcx\n"
        "  jne 1b\n"
        "  ret\n");

static long stmt_label(void)
{
    long a, b;
    __asm__ volatile("lea 1f(%%rip), %0\n"
                     "  mov g(%%rip), %%rcx\n"
                     "1:\n"
                     "  call 2f\n"
                     "2:\n"
                     "  pop %1\n"
                     : "=r"(a), "=r"(b) : : "rcx", "memory");
    return b - a;   /* `call 2f` is 5 bytes: label 2 is label 1 + 5 */
}

int main(void)
{
    unsigned char *p = (unsigned char *)probe();
    long r;
    printf("probe returns past its call: %d\n", p[0] == 0x48 && p[1] == 0x8b);
    r = skipper();
    printf("skipper: %ld, h untouched: %d\n", r, h == 0);
    r = looper();
    printf("looper: %ld, h: %ld\n", r, h);
    printf("statement labels 5 apart: %ld\n", stmt_label());
    return 0;
}
