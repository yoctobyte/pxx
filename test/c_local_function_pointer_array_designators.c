/* A block-scope array of function pointers with designators, as systemd's
   condition_test() writes its dispatch table; also an unsized one sized by
   its highest index, a short list zero-filled, `= {}`, a 2-D one in row
   braces, and a static const one. */
#include <stdio.h>
static int f1(int x) { return x + 1; }
static int f2(int x) { return x * 2; }
static int f3(int x) { return x - 3; }
int main(void) {
  int (*a[4])(int) = { [2] = f2, [0] = f1 };
  int (*b[])(int) = { f1, [3] = f3, f2 };
  int (*c[3])(int) = { f3 };
  int (*d[2])(int) = {};
  int (*e[2][2])(int) = { { f1, f2 }, { f3, f1 } };
  static int (*const s[3])(int) = { [1] = f2 };
  printf("%d %d %d %d | %d %d %d %d %d | %d %d %d | %d %d | %d | %d %d\n",
    a[0](10), a[1] == 0, a[2](10), a[3] == 0,
    (int)(sizeof b / sizeof b[0]), b[0](10), b[1] == 0, b[3](10), b[4](10),
    c[0](10), c[1] == 0, c[2] == 0, d[0] == 0, d[1] == 0, e[1][0](10), s[0] == 0, s[1](4));
  return 0;
}
