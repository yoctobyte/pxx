/* The host half of c_redefine_syms_driver.c: crtl's real malloc and printf,
   and the bsd_printf the driver's renamed printf call reaches. */
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
int drv_entry(int);
int bsd_printf(const char *fmt, ...)
{
  va_list ap;
  int n;
  printf("[bsd] ");
  va_start(ap, fmt);
  n = vprintf(fmt, ap);
  va_end(ap);
  return n;
}
int main(void)
{
  char *h = malloc(1000);
  h[999] = 'h';
  int u = drv_entry(21);
  printf("host %c %d\n", h[999], u);
  free(h);
  return 0;
}
