/* i386 inline asm in the forms Linux's 16-bit setup writes (cpuflags.c,
   pm.c, video.c), the ones that run in user mode: the x87 probe (fninit,
   fnstsw, fnstcw to memory), `.byte`, a "bdS" choice of register, a bare
   stosw between pushw/popw of %es, and a one-operand shift. The printed
   line is gcc -m32's. */
#include <stdio.h>

static int fpu_probe(void)
{
    unsigned short fcw = 0xffff, fsw = 0xffff;
    asm volatile("fninit ; fnstsw %0 ; fnstcw %1" : "+m" (fsw), "+m" (fcw));
    return fsw == 0 && (fcw & 0x103f) == 0x003f;
}

static int raw_bytes(int x)
{
    /* .byte 0x40 is inc %eax */
    asm volatile(".byte 0x40\n\t.byte 0x40, 0x40" : "+a" (x));
    return x;
}

static unsigned pick(unsigned seg, unsigned *where)
{
    unsigned out;
    asm volatile("movl %1, %0" : "=&D" (out) : "bdS" (seg), "c" (where));
    return out;
}

/* npad 16-bit cells, odd count first as one stosw, then pairs as stosl:
   video.c's restore_screen padding, with %es saved and reloaded from %ds */
static void pad(unsigned short *dst, unsigned npad)
{
    unsigned short ds;
    asm volatile("movw %%ds, %0" : "=r" (ds));
    asm volatile("pushw %%es ; "
                 "movw %2, %%es ; "
                 "shrw %%cx ; "
                 "jnc 1f ; "
                 "stosw \n\t"
                 "1: rep stosl ; "
                 "popw %%es"
                 : "+D" (dst), "+c" (npad)
                 : "bdS" (ds), "a" (0x07200720));
}

int main(void)
{
    unsigned short buf[9];
    unsigned i, sum = 0, w = 7;
    for (i = 0; i < 9; i++) buf[i] = 0;
    pad(buf, 7);
    for (i = 0; i < 9; i++) sum = sum * 3 + buf[i];
    printf("%d %d %u %u %x %x\n", fpu_probe(), raw_bytes(5), pick(42, &w), sum, buf[6], buf[7]);
    return 0;
}
