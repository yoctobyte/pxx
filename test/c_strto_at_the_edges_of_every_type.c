/* the four strto functions at the limits of their types, bad bases, white space */
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>
int main(void) {
  const char *n[] = {"-7", " \t\v\f\r\n-7x", "-0", "+12", "2147483647", "2147483648", "-2147483648", "-2147483649", "-4294967295", "-4294967296", "4294967295", "4294967296", "9223372036854775807", "9223372036854775808", "-9223372036854775808", "-9223372036854775809", "-18446744073709551615", "-18446744073709551616", "18446744073709551615", "18446744073709551616", "99999999999999999999z", "-0x10", "0x", "0xg", "010", "08", "", "-", "zz", "Zz", "- 1", "+-1"};
  int b[] = {0, 10, 16, 2, 36, 7, 1, 37, -1};
  for (int i = 0; i < (int)(sizeof n / sizeof *n); i++) for (int j = 0; j < 9; j++) { char *e; int t; printf("%s %d:", n[i], b[j]);
    e = (char *)n[i]; errno = 0; long l = strtol(n[i], &e, b[j]); t = errno; printf(" %ld %d %d", l, (int)(e - n[i]), t); e = (char *)n[i]; errno = 0; unsigned long u = strtoul(n[i], &e, b[j]); t = errno; printf(" %lu %d %d", u, (int)(e - n[i]), t);
    e = (char *)n[i]; errno = 0; long long q = strtoll(n[i], &e, b[j]); t = errno; printf(" %lld %d %d", q, (int)(e - n[i]), t); e = (char *)n[i]; errno = 0; unsigned long long w = strtoull(n[i], &e, b[j]); t = errno; printf(" %llu %d %d\n", w, (int)(e - n[i]), t); }
  errno = 5; strtoul("12", 0, 10); printf("%d %s\n", errno, sizeof(long) == 8 ? "64" : "32"); return 0; }
