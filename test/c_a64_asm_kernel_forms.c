/* aarch64 inline asm: the memory, exclusive, barrier and system-register
   forms of casm_a64_sys.inc with operands, run in user mode (the
   EL1-only ones are checked by encoding in test/casm_a64_encodings.s).
   feature-aarch64-kernel-mode-codegen */
#include <stdio.h>
static long cell = 40;
static long pair[2] = { 3, 4 };
static long out[2];
int main(void) {
  long v = 0, st = 1, t = 0, a = 0, b = 0, old = 0, tp = 0;
  long *pc = &cell, *pp = pair, *po = out;
  while (st != 0) {
    __asm__ volatile ("ldxr %0, [%2]\n\tadd %0, %0, #2\n\tstxr %w1, %0, [%2]\n\tdmb ish"
                      : "=&r"(v), "=&r"(st) : "r"(pc) : "memory");
  }
  __asm__ volatile ("ldp %0, %1, [%2]" : "=r"(a), "=r"(b) : "r"(pp) : "memory");
  __asm__ volatile ("stp %1, %0, [%2]\n\tdsb sy\n\tisb" :: "r"(a), "r"(b), "r"(po) : "memory");
  __asm__ volatile ("ldr %0, [%1, #8]" : "=r"(t) : "r"(po) : "memory");
  __asm__ volatile ("mrs %0, tpidr_el0" : "=r"(old));
  __asm__ volatile ("msr tpidr_el0, %0" :: "r"(0x5a5aL));
  __asm__ volatile ("mrs %0, tpidr_el0" : "=r"(tp));
  __asm__ volatile ("msr tpidr_el0, %0" :: "r"(old));
  __asm__ volatile ("mrs %0, cntvct_el0" : "=r"(v));
  printf("%ld %ld %ld %ld %lx %d\n", cell, out[0], out[1], t, tp, v > 0);
  /* labels inside the block: the usual exclusive retry loop, and a counted loop */
  __asm__ volatile ("1: ldaxr %0, [%2]\n\tadd %0, %0, #5\n\tstlxr %w1, %0, [%2]\n\tcbnz %w1, 1b"
                    : "=&r"(v), "=&r"(st) : "r"(pc) : "memory");
  a = 0; b = 10;
  __asm__ volatile ("cbz %1, 2f\n1:\tadd %0, %0, %1\n\tsub %1, %1, #1\n\tcmp %1, #0\n\tb.ne 1b\n2:\ttbz %0, #0, done\n\tadd %0, %0, #100\ndone:"
                    : "+r"(a), "+r"(b));
  printf("%ld %ld %ld\n", cell, a, b);
  return 0;
}
