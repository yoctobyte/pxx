/* A program -I directory with its own unistd.h (GRUB's gnulib) must not
   reach crtl's prototype pull: the pull writes `#include <unistd.h>` meaning
   crtl's header, and found the program's copy, which #errors without the
   program's config. ~100 GRUB host-tool compiles. Built with
   -Itest/fixtures/crtl_shadow_inc; gcc is the oracle. */
#define MY_CONFIG 1
#include <unistd.h>
#include <stdio.h>
int main(void) {
  char b[256];
  printf("%d %s\n", getpid() > 0, getcwd(b, sizeof b) ? "cwd" : "none");
  return 0;
}
