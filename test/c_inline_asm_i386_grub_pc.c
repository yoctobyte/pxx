/* i386 inline asm that GRUB's i386-pc build needs (pxx2's census): the
   rep/repne string ops, rep;bsf (tzcnt), bsr/bsf, xchg, pushfl/popfl, an
   indirect call, rdtsc/pause, and port I/O, cli/sti/hlt, wbinvd and rdmsr
   (privileged: compiled here, in a function that is never called). Run against gcc -m32.
   bug-c-i386-inline-asm-for-grub-pc */
#include <stdio.h>
#include <string.h>

static unsigned g = 0x1234;
static int seen;
static void cb(void) { seen = 7; }
void (*volatile cbp)(void) = cb;

struct desc { unsigned short limit; unsigned base; } __attribute__((packed));
static struct desc idt_desc, saved_desc;

void port_io(unsigned short port)
{
  unsigned char b;
  unsigned short w;
  unsigned l;
  __asm__ volatile("inb %1, %0" : "=a"(b) : "Nd"(port));
  __asm__ volatile("outb %0, %1" : : "a"(b), "Nd"(port));
  __asm__ volatile("inw %1, %0" : "=a"(w) : "Nd"(port));
  __asm__ volatile("outw %0, %1" : : "a"(w), "Nd"(port));
  __asm__ volatile("inl %1, %0" : "=a"(l) : "Nd"(port));
  __asm__ volatile("outl %0, %1" : : "a"(l), "Nd"(port));
  __asm__ volatile("inb $0x61, %0" : "=a"(b));
  __asm__ volatile("outb %0, $0x80" : : "a"(b));
  __asm__ volatile("cli; sti; hlt");
  __asm__ volatile("wbinvd; rdmsr" : : "c"(0x10) : "eax", "edx");
  /* GRUB gdb idt.c: a 6-byte descriptor through "m" */
  __asm__ volatile("sidt %0" : : "m"(saved_desc));
  __asm__ volatile("lidt %0" : : "m"(idt_desc));
}

int main(void)
{
  char buf[32], src[32];
  unsigned v = 0x00f0f000, r, flags;
  void *d;
  unsigned n;
  int i;

  for (i = 0; i < 32; i++) src[i] = (char)('a' + i % 26);
  d = buf; n = 16;
  __asm__ volatile("cld; rep stosb" : "+D"(d), "+c"(n) : "a"('x') : "memory");
  buf[16] = 0;
  printf("stosb %s\n", buf);
  {
    void *dd = buf, *ss = src;
    n = 4;
    __asm__ volatile("rep; movsl" : "+D"(dd), "+S"(ss), "+c"(n) : : "memory");
    buf[16] = 0;
    printf("movsl %s\n", buf);
  }
  {
    void *dd = src;
    n = 32;
    __asm__ volatile("repne scasb" : "+D"(dd), "+c"(n) : "a"('k') : "cc");
    printf("scasb left %u at %d\n", n, (int)((char *)dd - src));
  }
  __asm__("bsrl %1, %0" : "=r"(r) : "rm"(v));
  printf("bsr %u\n", r);
  __asm__("bsfl %1, %0" : "=r"(r) : "rm"(v));
  printf("bsf %u\n", r);
  /* libgcrypt's count_trailing_zeros: rep;bsf is tzcnt (bsf on older CPUs) */
  __asm__("rep;bsfl %1,%0" : "=r"(r) : "rm"(v) : "cc");
  printf("rep;bsf %u\n", r);
  {
    unsigned lo, hi, lo2, hi2;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    __asm__ volatile("pause; rdtsc" : "=a"(lo2), "=d"(hi2));
    printf("rdtsc moves %d\n", ((unsigned long long)hi2 << 32 | lo2) > ((unsigned long long)hi << 32 | lo));
  }
  {
    /* grub_cpuid under __PIC__: ebx saved around cpuid by xchgl with a
       register operand */
    unsigned a, b, c, dx;
    __asm__ volatile("xchgl %%ebx, %1; cpuid; xchgl %%ebx, %1"
                     : "=a"(a), "=r"(b), "=c"(c), "=d"(dx) : "0"(0));
    printf("cpuid max>0 %d, vendor %.4s\n", a > 0, (char *)&b);
  }
  r = 99;
  __asm__ volatile("xchgl %0, %1" : "=r"(r), "=r"(v) : "0"(r), "1"(v));
  printf("xchg %x %u\n", r, v);
  __asm__ volatile("pushfl; popl %0" : "=r"(flags));
  printf("pushfl IF=%u\n", (flags >> 9) & 1);
  __asm__ volatile("pushfl; popfl" ::: "cc");
  __asm__ volatile("calll *%0" : : "r"(cbp) : "eax", "ecx", "edx", "memory");
  printf("call %d\n", seen);
  printf("port_io %d\n", port_io != 0);
  return 0;
}
