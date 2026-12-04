/* __builtin_constant_p of a CALL inside a constant expression answers 0,
   as gcc does, instead of refusing the call: systemd INDEX_TO_MASK asserts
   `choose_expr(__builtin_constant_p(i), i, 0) < 64` with i a call. */
#include <stdio.h>
static int g(int h) { return h + 1; }
int main(int argc, char **argv) {
  (void)argv;
  _Static_assert(__builtin_choose_expr(__builtin_constant_p(5), 5, 0) < 64, "a");
  _Static_assert(__builtin_choose_expr(__builtin_constant_p(g(argc)), g(argc), 0) < 64, "b");
  _Static_assert(__builtin_constant_p(g(argc)) == 0, "c");
  _Static_assert(__builtin_choose_expr(0, g(argc), 7) == 7, "d");
  printf("%d\n", g(argc));
  return 0;
}
