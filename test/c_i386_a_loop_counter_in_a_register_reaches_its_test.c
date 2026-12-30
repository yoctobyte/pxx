/* i386: `i` took esi in part of the function and kept its frame slot in the
   rest, so the first loop never ended; strtof and strtold crashed on it.
   bug-c-i386-a-register-local-is-half-in-its-frame-slot */
#include <stdio.h>
#include <stdlib.h>
__attribute__((noinline)) static int shl(unsigned int *n, int *len, int s) {
  int w = s >> 5, b = s & 31, i;
  if (b) {
    unsigned int c = 0;
    for (i = 0; i < *len; i++) {
      unsigned int t = n[i];
      if (i > 9) return 99;
      n[i] = (t << b) | c; c = t >> (32 - b);
    }
    if (c) n[(*len)++] = c;
  }
  if (w) {
    for (i = *len - 1; i >= 0; i--) n[i + w] = n[i];
    for (i = 0; i < w; i++) n[i] = 0;
    *len += w;
  }
  return i;
}
int main(void) {
  unsigned int n[20] = { 5 }; int l = 1, r = shl(n, &l, 30);
  printf("%d %d %u %u\n", r, l, n[0], n[1]);
  r = shl(n, &l, 69); printf("%d %d %u %u %u\n", r, l, n[2], n[3], n[4]);
  printf("%g %g %g\n", (double)strtof("3.5", 0), strtod("-1.25e10", 0), (double)strtold("0.1", 0));
  return 0;
}
