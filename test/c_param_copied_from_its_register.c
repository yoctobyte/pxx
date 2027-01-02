/* -O2/-O3 x86-64: a parameter kept in r14/r15 (or r12..r15) for a loop is
 * copied from its own argument register when nothing has run since the
 * prologue spilled it -- mov / movsxd / a 32-bit mov, the same canonical
 * value the frame load gave. int (negative), unsigned (top bit set), long and
 * pointer params, all read in loops. Row c_argcopy counts PXXDBG a.argcopy.
 * sum_buf has a local array, so -fstack-protector-strong guards it: the
 * canary store between the spills and the init uses r11 only, and the copy
 * must still happen there. */
#include <stdio.h>

static long sum_int(int n, int bias) {
  long s = 0;
  for (int i = 0; i < 5; i++) s += (long)n * i + bias;
  return s;
}
static unsigned long sum_uns(unsigned u, unsigned v) {
  unsigned long s = 0;
  for (int i = 0; i < 3; i++) s += (unsigned long)u + v;
  return s;
}
static long sum_ptr(const long *p, long n) {
  long s = 0;
  for (long i = 0; i < n; i++) s += p[i];
  return s;
}

static long sum_buf(const char *s, long n) {
  char buf[16];
  long t = 0;
  for (long i = 0; i < n && i < 16; i++) buf[i] = s[i];
  for (long i = 0; i < n && i < 16; i++) t += buf[i];
  return t;
}

/* The arguments are read from volatiles: a constant argument of a static
   function is propagated into its body, and a parameter it replaces is not
   read in the loop, so it is never made resident (the row counted 4 of 8). */
static volatile int in_n = -7, in_bias = -100000;
static volatile unsigned in_u = 0xFFFFFFF0u, in_v = 0x80000001u;
static volatile long in_len = 5, in_blen = 11;

int main(void) {
  long a[5] = {1, -2, 30, -400, 5000};
  printf("%ld\n", sum_int(in_n, in_bias));
  printf("%lu\n", sum_uns(in_u, in_v));
  printf("%ld\n", sum_ptr(a, in_len));
  printf("%ld\n", sum_buf("pxx-argcopy", in_blen));
  return 0;
}
