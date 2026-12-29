/* %n in its sizes; %.3s of a buffer without a terminator */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
int main(void) {
  int a, d; short b; signed char c; long l; long long ll;
  printf("abc%n %d%hn|%s%hhn\n", &a, 42, &b, "tail", &c);
  printf("%d %d %d\n", a, b, c);
  printf("%5d%ln%.2f%lln\n", 7, &l, 1.5, &ll);
  printf("%ld %lld\n", l, ll);
  char s[8];
  sprintf(s, "%.4s%n", "abcdefgh", &d);
  printf("%s %d\n", s, d);
  /* no terminator before the end of the page */
  char *p = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  mprotect(p + 4096, 4096, PROT_NONE);
  memcpy(p + 4093, "xyz", 3);
  printf("[%.3s] [%-5.2s]\n", p + 4093, p + 4094);
  return 0;
}
