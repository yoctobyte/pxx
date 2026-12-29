/* weekday and day of the year follow from the date; ranges, zones, weeks */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
/* every conversion strptime has, on dates that are right and dates that are not */
static void t(const char *s, const char *f) {
  struct tm m; memset(&m, 0, sizeof m); m.tm_mday = 1;
  char *r = strptime(s, f, &m);
  if (!r) { printf("[%s] [%s] -> 0\n", s, f); return; }
  printf("[%s] [%s] -> %d %d %d %d:%d:%d w%d y%d %ld rest [%s]\n", s, f, m.tm_year, m.tm_mon, m.tm_mday, m.tm_hour, m.tm_min, m.tm_sec, m.tm_wday, m.tm_yday, (long)m.tm_gmtoff, r);
}
static unsigned sd = 7; static unsigned rn(unsigned n) { sd = sd * 1103515245u + 12345; return (sd >> 16) % n; }
int main(void) {
  static const char *const f[] = { "%Y-%m-%d", "%Y-%m-%d %H:%M:%S", "%F %T", "%D", "%d/%m/%y", "%C%y", "%y", "%a %d %b %Y", "%A, %d %B %Y", "%I:%M %p", "%p %I", "%r", "%R", "%j", "%Y %j", "%Y%j", "%Y %U %w", "%Y %W %u", "%Y %U %a", "%Y-W%V", "%G", "%g", "%s", "%z", "%F%z", "%F %Z", "%T %Z", "%e", "%k", "%l %p", "%n%d", "%t%m", "%%", "%%%d", "%c", "%x", "%X", "%Od", "%-d", "%_H", "%m%d", "%H%M%S", "%d%m%Y", "%S", "%Q", "%", "%h", "%m %j", "%d", "%b %j %Y", "%H:%M %p", "%w", "%u", "%M" };
  static const char *const s[] = { "2024-02-29", "2023-02-29", "2024-12-31 23:59:60", "12/31/99", "31/12/68", "31/12/69", "1999", "19", "69", "Thu 29 Feb 2024", "thursday, 1 march 1900", "12:30 AM", "12:30 pm", "PM 11", "am 12", "01:02:03 PM", "366", "2024 366", "2023365", "2024 1 6", "2024 53 1", "2024 09 Thu", "2024-W09", "86400", "+0130", "-01:30", "+05", "Z", "+0199", "2024-02-29+0200", "2024-02-29 CET x", "13:14:15 UTC", " 7", "24", "1", "7", "8", "99", "12", "13", "%", "%5", "Thu Feb 29 13:14:15 2024", "0229", "131415", "29022024", "61", "62", "-5", "", "abc", "Feb", "2 60", "Mar 60 2024", "13:14 PM", "9:5", "2024- 2- 9", "20240", "10000", "0101-01-01", "1600-02-29", "2100-03-01" };
  int nf = sizeof f / sizeof *f, ns = sizeof s / sizeof *s, i, j; setenv("TZ", "UTC", 1); tzset();
  for (i = 0; i < nf; i++) for (j = 0; j < ns; j++) { struct tm m; memset(&m, 0, sizeof m); if (strptime(s[j], f[i], &m)) t(s[j], f[i]); }
  for (i = 0; i < 300; i++) { char b[60]; int y = rn(9999), k = rn(nf - 1); static const char *const g[] = { "%04d-%02d-%02d", "%04d %d %d", "%02d:%02d:%02d", "%d/%d/%d", "%d%d%d" };
    int w = rn(5); int p = w < 2 ? y % 9800 + 100 : 1 + rn(25), q = rn(w == 1 ? 55 : 14), z = rn(33); snprintf(b, 60, g[w], p, q, z); t(b, f[k]); }
  return 0; }
