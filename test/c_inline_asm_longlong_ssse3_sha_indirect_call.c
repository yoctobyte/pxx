/* GRUB's x86_64-efi inline asm (pxx2's GRUB 2.14 census):
   - libgcrypt's longlong.h: sub_ddmmss ties an input to an "=&r"
     earlyclobber output (refused before; gcc accepts it), mulq, divq;
   - lib/i386/backtrace.c: `callq *%rax`;
   - sha256-intel-shaext.c: paddd, pshufb, palignr, shufps (run here) and
     sha256rnds2/msg1/msg2 (only compiled: run only on a CPU with SHA-NI).
   bug-c-inline-asm-indirect-call-div-and-tied-earlyclobber,
   feature-c-inline-asm-ssse3-and-sha-ni */
#include <stdio.h>
#include <string.h>

typedef unsigned long U;
#define sub_ddmmss(sh, sl, ah, al, bh, bl) \
  __asm__ ("subq %5,%1\n" "sbbq %3,%0" : "=r" ((sh)), "=&r" ((sl)) \
           : "0" ((U)(ah)), "g" ((U)(bh)), "1" ((U)(al)), "g" ((U)(bl)) : "cc")
#define add_ssaaaa(sh, sl, ah, al, bh, bl) \
  __asm__ ("addq %5,%1\n" "adcq %3,%0" : "=r" ((sh)), "=&r" ((sl)) \
           : "0" ((U)(ah)), "g" ((U)(bh)), "1" ((U)(al)), "g" ((U)(bl)) : "cc")
#define umul_ppmm(w1, w0, u, v) \
  __asm__ ("mulq %3" : "=a" ((w0)), "=d" ((w1)) : "0" ((U)(u)), "rm" ((U)(v)) : "cc")
#define udiv_qrnnd(q, r, n1, n0, d) \
  __asm__ ("divq %4" : "=a" ((q)), "=d" ((r)) \
           : "0" ((U)(n0)), "1" ((U)(n1)), "rm" ((U)(d)) : "cc")

static U gd = 7;
static U seen;
static void cb(U bp) { seen = bp + 1 != 0; }
void (*volatile cbp)(U) = cb;

static unsigned char a[16], b[16], out[16], mask[16];

static void show(const char *name)
{
  int i;
  printf("%s:", name);
  for (i = 0; i < 16; i++) printf(" %02x", out[i]);
  printf("\n");
}

/* never called on a CPU without SHA-NI: it is here to be ENCODED */
void sha_rounds(unsigned char *p)
{
  __asm__ volatile("movdqu (%0), %%xmm0\n\t"
                   "movdqu 16(%0), %%xmm1\n\t"
                   "sha256msg1 %%xmm1, %%xmm2\n\t"
                   "sha256msg2 %%xmm9, %%xmm2\n\t"
                   "sha256rnds2 %%xmm0, %%xmm1, %%xmm2\n\t"
                   "sha256rnds2 %%xmm2, %%xmm1\n\t"
                   "movdqu %%xmm2, 32(%0)"
                   : : "r"(p) : "memory", "xmm0", "xmm1", "xmm2", "xmm9");
}

int main(void)
{
  U h, l, q, r, w1, w0, d = 1000003;
  int i;
  sub_ddmmss(h, l, 0, 5, 0, 9);
  printf("sub %lx %lx\n", h, l);
  add_ssaaaa(h, l, 1, ~0UL, 2, 3);
  printf("add %lx %lx\n", h, l);
  umul_ppmm(w1, w0, 0xfedcba9876543210UL, 0x123456789UL);
  printf("mul %lx %lx\n", w1, w0);
  udiv_qrnnd(q, r, 5UL, 0x1234UL, d);
  printf("div %lu %lu\n", q, r);
  udiv_qrnnd(q, r, 0UL, 100UL, gd);
  printf("div %lu %lu\n", q, r);
  __asm__ volatile ("movq %%rsp, %%rdi\n" "callq *%%rax" : : "a"(cbp)
                    : "rdi", "rsi", "rdx", "rcx", "r8", "r9", "r10", "r11", "memory");
  printf("callq %lu\n", seen);

  for (i = 0; i < 16; i++) { a[i] = (unsigned char)(i * 17 + 3); b[i] = (unsigned char)(250 - i * 9); mask[i] = (unsigned char)((i * 7) & 15); }
  mask[5] = 0x80;
  __asm__ volatile("movdqu %1, %%xmm1\n\t" "movdqu %2, %%xmm2\n\t"
                   "paddd %%xmm1, %%xmm2\n\t" "movdqu %%xmm2, %0"
                   : "=m"(out) : "m"(a), "m"(b) : "xmm1", "xmm2");
  show("paddd");
  __asm__ volatile("movdqu %1, %%xmm9\n\t" "movdqu %2, %%xmm10\n\t"
                   "paddq %%xmm9, %%xmm10\n\t" "psubd %%xmm9, %%xmm10\n\t"
                   "psubq %%xmm9, %%xmm10\n\t" "movdqu %%xmm10, %0"
                   : "=m"(out) : "m"(a), "m"(b) : "xmm9", "xmm10");
  show("paddq/psub");
  __asm__ volatile("movdqu %1, %%xmm3\n\t" "pshufb %2, %%xmm3\n\t" "movdqu %%xmm3, %0"
                   : "=m"(out) : "m"(a), "m"(mask) : "xmm3");
  show("pshufb");
  __asm__ volatile("movdqu %1, %%xmm4\n\t" "movdqu %2, %%xmm12\n\t"
                   "palignr $5, %%xmm12, %%xmm4\n\t" "movdqu %%xmm4, %0"
                   : "=m"(out) : "m"(a), "m"(b) : "xmm4", "xmm12");
  show("palignr");
  __asm__ volatile("movdqu %1, %%xmm5\n\t" "movdqu %2, %%xmm6\n\t"
                   "shufps $0xb1, %%xmm6, %%xmm5\n\t" "movdqu %%xmm5, %0"
                   : "=m"(out) : "m"(a), "m"(b) : "xmm5", "xmm6");
  show("shufps");
  printf("sha fn %d\n", sha_rounds != 0);
  return 0;
}
