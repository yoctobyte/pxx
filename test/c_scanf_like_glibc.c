/* every input as a string and as a stream */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
/* each input as a string and as a stream: the count, %n and what is left */
static void one(const char *in, const char *fmt, int kind) {
  union { long long ll; double d; float f; long double ld; char s[64]; } u[2];
  for (int k = 0; k < 2; k++) {
    int n = -1, r; char rest[64] = "";
    memset(u, 0, sizeof u);
    if (k == 0) r = sscanf(in, fmt, &u[0], &u[1], &n);
    else {
      FILE *f = tmpfile(); fputs(in, f); rewind(f);
      r = fscanf(f, fmt, &u[0], &u[1], &n);
      rest[fread(rest, 1, 63, f)] = 0; fclose(f);
    }
    printf("[%s] [%s] %d ", in, fmt, r);
    for (int i = 0; i < 2; i++) switch (kind) {
      case 0: printf("%lld ", u[i].ll); break;
      case 1: printf("%g ", u[i].d); break;
      case 2: printf("%g ", u[i].f); break;
      default: printf("<%s> ", u[i].s);
    }
    printf("%d rest [%s]\n", n, rest);
  }
}
int main(void) {
  static const char *const ints[] = { "12 34", "-5+6", "0x1f 010", "", "  ", "x", "-", "-x", "0x", "0xg 1", "007 08", "18446744073709551615 9223372036854775808", "99999999999 1", "5", " 5 ,6", "1,2", "+ 1" };
  static const char *const ifm[] = { "%d %d%n", "%i%i%n", "%u%u%n", "%x%x%n", "%o%o%n", "%lld%lld%n", "%llu%llu%n", "%hhd%hd%n", "%2d%1d%n", "%jd%jd%n", "%zu%zu%n", "%td%td%n", "%*d%d%n", "%d,%d%n", "%d ,%d%n", "%5%%d", "%*d" };
  for (unsigned i = 0; i < sizeof ints / sizeof *ints; i++) for (unsigned j = 0; j < sizeof ifm / sizeof *ifm; j++) one(ints[i], ifm[j], 0);
  static const char *const fl[] = { "1.5 2.5", "1.2.3", "1e+", "1e5 -2E-3", ".5 5.", ".", "0x1p3 0x.8", "inf -INFINITY", "nan 1", "infx 1", "in 1", "1e5x", "-.e1", "0x 1", "123456 7" };
  for (unsigned i = 0; i < sizeof fl / sizeof *fl; i++) { one(fl[i], "%lf%lf%n", 1); one(fl[i], "%f %f%n", 2); one(fl[i], "%3lf%2lf%n", 1); }
  static const char *const st[] = { "abc def", "  ab", "a,b;c", "", "]x-z", "abcdefgh", "12ab", "%5" };
  static const char *const sfm[] = { "%s%s%n", "%2s%3s%n", "%c%c%n", "%3c%2c%n", "%[a-c]%s%n", "%[^,],%[^;]%n", "%[]x-]%s%n", "%*2s%s%s", "%*[a-z]%s%s", "%%%s%s", "%[0-9]%[a-z]%n", " %c%s", "a%sx%s" };
  for (unsigned i = 0; i < sizeof st / sizeof *st; i++) for (unsigned j = 0; j < sizeof sfm / sizeof *sfm; j++) one(st[i], sfm[j], 3);
  char *a = 0, *b = 0; wchar_t *w = 0, wb[8] = { 0 }; void *p = 0; long double ld = 0;
  int r = sscanf("hello [x y] wide 0x1234 2.5 q", "%ms [%m[^]]] %mls %p %Lf %lc", &a, &b, &w, &p, &ld, wb);
  printf("%d %s %s %ls %p %.1Lf %d\n", r, a, b, w, p, ld, (int)wb[0]); free(a); free(b); free(w);
  return 0;
}
