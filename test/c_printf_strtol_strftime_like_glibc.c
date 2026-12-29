/* every format with every value */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#include <float.h>
#include <time.h>
int main(void) {
  setenv("TZ", "UTC", 1);
  static const char *f[] = { "%d", "%5d|", "%-5d|", "%05d", "%+d", "% d", "%.3d", "%8.3d|", "%-8.3d|", "%+08d", "%x", "%#x", "%#o", "%X", "%u", "%hhd", "%hd", "%i" };
  static const int v[] = { 0, 1, -1, 42, -12345, INT_MAX, INT_MIN };
  for (int i = 0; i < 18; i++) { for (int j = 0; j < 7; j++) { printf(f[i], v[j]); putchar(' '); } puts(""); }
  static const char *g[] = { "%f", "%.0f", "%.3f", "%10.2f|", "%-10.2f|", "%+.1f", "%e", "%.0e", "%.10e", "%g", "%.3g", "%#g", "%G", "%a", "%.2a", "%010.3f", "%#.0f", "%.15g", "%.17g", "%'.2f" };
  static const double d[] = { 0, -0.0, 1, 0.5, 1.5, 2.5, 0.1, 123456.789, 1e10, 1e-10, 1e300, 5e-324, DBL_MAX, 9.995, 99999.95, 0.0001, 0.00001234 };
  for (int i = 0; i < 20; i++) { for (int j = 0; j < 17; j++) { printf(g[i], d[j]); putchar(' '); } puts(""); }
  static const char *n[] = { "0", "12abc", " -7", "+5", "0x1F", "-0x1f", "077", "zz", "", "9223372036854775807", "9223372036854775808", "-9223372036854775809", "0x", "1e3", "--1" };
  static const int b[] = { 0, 10, 16, 8, 36, 2 };
  for (int i = 0; i < 15; i++) { for (int j = 0; j < 6; j++) { char *e; long l = strtol(n[i], &e, b[j]); printf("%ld,%d ", l, (int)(e - n[i])); unsigned long u = strtoul(n[i], &e, b[j]); printf("%u,%d ", (unsigned)u, (int)(e - n[i])); } char *e; double x = strtod(n[i], &e); printf("%g,%d %d\n", x, (int)(e - n[i]), i == 9 || i == 10 || i == 11 ? 0 : atoi(n[i])); }
  static const char *t[] = { "%a %A %b %B %d %e %H %I %j %m %M %p %S %U %w %W %x %X %y %Y %%", "%C %D %F %g %G %h %R %T %u %V %s %z %Z %^A %#p %#Z %3S %_5d %-H %r %c", "%-d %_d %05d %^a" }; for (int i = 0; i < 9; i++) { time_t s = i * 40000000LL + 1000; struct tm *m = gmtime(&s); for (int j = 0; j < 3; j++) { char o[200]; strftime(o, 200, t[j], m); puts(o); } printf("%d\n", mktime(m) == s); }
  static const char *p[] = { "abc", "", "a", "abcabc", "b" }; for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) { char *x = strstr(p[i], p[j]); printf("%d %d %zu %zu %d ", x ? (int)(x - p[i]) : -1, (strcmp(p[i], p[j]) > 0) - (strcmp(p[i], p[j]) < 0), strspn(p[i], p[j]), strcspn(p[i], p[j]), strncmp(p[i], p[j], 1) == 0); } puts("");
  return 0;
}
