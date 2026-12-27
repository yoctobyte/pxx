/* Linux's _static_cpu_has(bit): an always_inline function whose asm goto
   takes the parameter as "i" operands (a feature number, a mask, and the
   address of a byte inside a global), branches into .altinstr_aux and has
   an ALTERNATIVE replacement `jmp %l[t_no]`.

   pxx does not inline: each call with a literal argument calls a copy of
   the function with the argument in place of the parameter. The aux code
   goes into the function's own code behind a jump, and the replacement's
   jump back into the code is a PC32 the routine fills in.

   Checked at run time: first unpatched (the jump into the aux code tests the
   bit), then with the replacement applied the way apply_alternatives does it
   (the jmp copied over the original, its displacement re-based), which must
   reach t_no. The table is in pxx_alt, not .altinstructions, for
   __start_/__stop_ symbols to name it. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include <unistd.h>

struct cpuinfo { int a; unsigned x86_capability[4]; };
struct cpuinfo boot_cpu_data = { 7, { 0x10, 0x200, 0, 0x80000000u } };

struct alt { int32_t instr, repl; uint32_t ft; uint8_t ilen, rlen; } __attribute__((packed));

static inline __attribute__((always_inline)) int has(unsigned short bit)
{
    asm goto("661:\n\t"
             "jmp 6f\n"
             "662:\n"
             ".skip -(((665f-664f)-(662b-661b)) > 0) * ((665f-664f)-(662b-661b)),0x90\n"
             "663:\n"
             ".pushsection pxx_alt,\"a\"\n"
             " .long 661b - .\n"
             " .long 664f - .\n"
             " .4byte %c[feature]\n"
             " .byte 663b-661b\n"
             " .byte 665f-664f\n"
             ".popsection\n"
             ".pushsection .altinstr_replacement, \"ax\"\n"
             "664:\n\t"
             "jmp %l[t_no]\n"
             "665:\n"
             ".popsection\n"
             ".pushsection .altinstr_aux,\"ax\"\n"
             "6:\n"
             " testb %[bitnum], %a[cap_byte]\n"
             " jnz %l[t_yes]\n"
             " jmp %l[t_no]\n"
             ".popsection\n"
             : : [feature] "i"(bit),
                 [bitnum] "i"(1 << (bit & 7)),
                 [cap_byte] "i"(&((const char *)boot_cpu_data.x86_capability)[bit >> 3])
             : : t_yes, t_no);
t_yes:
    return 1;
t_no:
    return 0;
}

static __attribute__((noinline)) int f4(void) { return has(( 0*32+ 4)); }
static __attribute__((noinline)) int f3(void) { return has(( 0*32+ 3)); }
static __attribute__((noinline)) int f41(void) { return has(( 1*32+ 9)); }
static __attribute__((noinline)) int f127(void) { return has(( 3*32+31)); }

extern struct alt __start_pxx_alt[], __stop_pxx_alt[];

int main(void)
{
    struct alt *a;
    long pg = sysconf(_SC_PAGESIZE);
    int n = 0;
    printf("%d %d %d %d\n", f4(), f3(), f41(), f127());
    /* apply every entry: copy the replacement, re-base a jmp rel32 */
    for (a = __start_pxx_alt; a < __stop_pxx_alt; a++)
    {
        uint8_t *instr = (uint8_t *)&a->instr + a->instr;
        uint8_t *repl = (uint8_t *)&a->repl + a->repl;
        uint8_t buf[16];
        uintptr_t p0 = (uintptr_t)instr & ~(uintptr_t)(pg - 1);
        if (a->rlen > a->ilen || a->rlen > sizeof buf) continue;
        memcpy(buf, repl, a->rlen);
        if (a->rlen == 5 && buf[0] == 0xe9)
        {
            int32_t d;
            memcpy(&d, buf + 1, 4);
            d += (int32_t)(repl - instr);
            memcpy(buf + 1, &d, 4);
        }
        else if (a->rlen == 2 && buf[0] == 0xeb)
            buf[1] = (uint8_t)(buf[1] + (repl - instr));
        mprotect((void *)p0, (size_t)pg * 2, PROT_READ | PROT_WRITE | PROT_EXEC);
        memcpy(instr, buf, a->rlen);
        memset(instr + a->rlen, 0x90, a->ilen - a->rlen);
        mprotect((void *)p0, (size_t)pg * 2, PROT_READ | PROT_EXEC);
        n++;
    }
    printf("%d %d %d %d %d\n", n > 0, f4(), f3(), f41(), f127());
    return 0;
}
