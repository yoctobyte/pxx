/* A local that is only ever given one constant reads as that constant, in its
 * own type: signed char s = 200 is -56. Against gcc.
 * bug-c-a-constant-local-reads-as-the-unconverted-literal */
#include <stdio.h>
#include <stdbool.h>
enum e { A, B };
int main(void) {
  char c = 300, c2 = 200; signed char s = 200; unsigned char u = -1; short h = 70000; unsigned short uh = -1;
  unsigned ui = -1; int i = 4294967295u; bool b = 5; long long l = 0x1ffffffffLL; int q __attribute__((mode(QI))) = 300;
  unsigned w __attribute__((mode(HI))) = 70000; int lt; int two = 3000000000u; enum e en = 1; unsigned long long ul = -1; unsigned uq __attribute__((mode(QI))) = 511;
  char d; d = 300; _Bool z; z = 256; unsigned char k; k = 256; lt = 0x100000005LL;
  printf("%d %d %d %d %d %u %d %d %lld\n", c, s, u, h, uh, ui, i, b, l);
  printf("%d %u %d %d %d %llu %u\n", q, w, lt, two, en, ul, uq);
  printf("%d %d %d\n", d, z, k);
  printf("%d\n", c2); if (c2 < 0) puts("c2 neg");
  if (k) puts("k set"); else puts("k zero");
  if (z == 1) puts("z one");
  if (ui > 5) puts("ui big");
  if (s < 0) puts("s neg");
  if (u == 255) puts("u 255"); if (q == 44) puts("q 44"); if (uq + 1 == 256) puts("uq"); if (!k) puts("not k");
  printf("%zu %d %d\n", sizeof(c), u + 1, (int)(ui / 2 > 100));
  printf("%u %d\n", ui + 1, ui >> 31 == 1);
  return 0;
}
