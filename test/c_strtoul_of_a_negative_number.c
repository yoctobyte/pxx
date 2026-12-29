/* strtoul negates in unsigned long, whatever its width */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char top[40], over[40]; char *e;
  sprintf(top, "-%lu", ULONG_MAX); sprintf(over, "%lu0", ULONG_MAX);
  errno = 0; printf("%d", strtoul("-7x", &e, 10) == 0 - 7UL); printf(" %c %d\n", *e, errno);
  printf("%d", strtoul(top, &e, 0) == 1); printf(" %d %d\n", *e, errno);
  printf("%d", strtoul(over, &e, 0) == ULONG_MAX); printf(" %d %d\n", *e, errno == ERANGE);
  errno = 0; printf("%d", strtol(over, &e, 0) == LONG_MAX); printf(" %d %d\n", *e, errno == ERANGE);
  errno = 0; printf("%d", strtoul("12", 0, 37) == 0); printf(" %d\n", errno == EINVAL);
  return 0;
}
