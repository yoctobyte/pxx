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

int main(void) {
  long a[5] = {1, -2, 30, -400, 5000};
  printf("%ld\n", sum_int(-7, -100000));
  printf("%lu\n", sum_uns(0xFFFFFFF0u, 0x80000001u));
  printf("%ld\n", sum_ptr(a, 5));
  printf("%ld\n", sum_buf("pxx-argcopy", 11));
  return 0;
}
