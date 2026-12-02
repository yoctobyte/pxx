#include <stdio.h>
/* FreeBSD sys/linker_set.h: SET_DECLARE's weak externs, and __MAKE_SET's
   `__asm__(".weak ...")` statements expanded inside a function body. */
extern int __attribute__((weak)) *__start_set_demo;
extern int __attribute__((weak)) *__stop_set_demo;
static int bump(int x) {
  __asm__(".weak __start_set_demo");
  __asm__(".weak __stop_set_demo\n\t.globl bump_marker");
  return x + 1;
}
int main(void) {
  printf("%d %d\n", bump(41), &__start_set_demo == &__stop_set_demo);
  return 0;
}
