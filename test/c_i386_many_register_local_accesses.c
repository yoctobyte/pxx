/* i386, -O2: a loop whose locals live in registers and are used more than a
   thousand times: the rows of displacement bytes to remove ran out. */
#include <stdio.h>
#define S(k) s += i * ((k) + 3); if (s & (1u << ((k) % 20))) t ^= s + i; else s -= t;
#define S4(k) S(k) S(k + 1) S(k + 2) S(k + 3)
#define S16(k) S4(k) S4(k + 4) S4(k + 8) S4(k + 12)
#define S64(k) S16(k) S16(k + 16) S16(k + 32) S16(k + 48)
#define S256(k) S64(k) S64(k + 64) S64(k + 128) S64(k + 192)
static unsigned f(unsigned n)
{
  unsigned i, s = 0, t = 1;
  for (i = 0; i < n; i++) { S256(0) S256(256) S64(512) }
  return s ^ t;
}
int main(void) { printf("%u %u\n", f(3), f(1000)); return 0; }
