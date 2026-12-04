/* The caller and the wrapper for c_link_wrap_lib.c (pxx --link --wrap=reg). */
#include <stdio.h>
int reg(int);
int reg_twice(int);
int __real_reg(int);
int __wrap_reg(int x) { return 1000 + __real_reg(x); }
int main(void)
{
  printf("%d %d\n", reg(1), reg_twice(10));
  return 0;
}
