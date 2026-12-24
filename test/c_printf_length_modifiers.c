/* printf's z, t, j, h and hh length modifiers (crtl read %zu as an int) */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
int main(void) {
  size_t z = 0x3fffffffffffffffUL;
  ptrdiff_t t = -0x123456789aL;
  intmax_t j = -0x7fffffffffffffffLL;
  printf("%zu %zx %zd %td %tx %jd %jx\n", z, z, (size_t)5, t, (ptrdiff_t)0x1234567890L, j, (uintmax_t)j);
  printf("%hu %hd %hhu %hhd %hx %hhx %d\n", (unsigned short)-1, (short)-2, (unsigned char)255, (signed char)-56, 0x12345, 0x1ff, 7);
  printf("%5zu|%-6zx|%010zd\n", (size_t)42, (size_t)255, (size_t)99);
  return 0;
}
