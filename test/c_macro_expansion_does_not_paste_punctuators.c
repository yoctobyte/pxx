/* A macro expansion spliced next to a punctuator stays a separate token:
   `#define K -1` then `-K` is `-` `-1`, not `--1` (systemd keyring table
   designators `[-KEY_SPEC_THREAD_KEYRING]`). Stringification still has no
   space there, as gcc. */
#include <stdio.h>
#define K1 -1
#define K2 -2
#define P +1
#define NEG(x) -x
#define AMP &
#define EQ =
#define STR(x) #x
#define XSTR(x) STR(x)
#define ID(x) x
static const char *t[] = { [-K1] = "one", [-K2] = "two" };
int main(void) {
  int z = 5, *pz = &z, x = -K1, y = +P, w = z-K1, n = NEG(-3), m = NEG(K1);
  int b = z AMP&z == 0, e = (z EQ 5), f = ID(-)ID(-)z;
  printf("%d %d %d %d %d %d %d\n", x, y, w, n, m, b, e);
  printf("%d %s %s %d %d\n", (int)(sizeof t / sizeof t[0]), t[1], t[2], f, *pz);
  printf("%s|%s|%s|%s\n", XSTR(-K1), XSTR(NEG(-3)), XSTR(a-K1), STR(-K1));
  return 0;
}
#if -K1 != 1 || NEG(K1) != 1 || -K2 + K1 != 1
#error "#if paste"
#endif
