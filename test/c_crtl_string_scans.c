/* strlen, strcmp and memchr by words: every start offset and length, the string
   ending at the last byte before an unreadable page, and bytes (0x01, 0x80,
   0xff) next to the one looked for.
   perf-crtl-string-scans-went-one-byte-at-a-time */
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#ifndef PG
#define PG 65536
#endif
static int sgn (int x) { return (x > 0) - (x < 0); }
int main (void)
{
  static const unsigned char fill[] = { 1, 0x80, 0xff, 0x7f, 'a' };
  unsigned char *m = mmap (0, 4 * PG, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  unsigned char *a, *b;
  long runs = 0, bad = 0;
  int n, i, k, f, d;
  if (m == MAP_FAILED || mprotect (m + PG, PG, PROT_NONE) || mprotect (m + 3 * PG, PG, PROT_NONE)) return 2;
  for (f = 0; f < 5; f++)
    for (n = 0; n < 40; n++)
      {
        /* a string of n bytes ending right before the unreadable page */
        a = m + PG - n - 1;
        memset (a, fill[f], n);
        a[n] = 0;
        if (a > m) a[-1] = 0;
        runs++; if (strlen ((char *) a) != (size_t) n) bad++;
        runs++; if (memchr (a, 0, n + 1) != a + n) bad++;
        runs++; if (memchr (a, 0, n) != 0) bad++;
        runs++; if (memchr (a, fill[f] ^ 0x81, n) != 0) bad++;
        for (i = 0; i < n; i++)
          {
            a[i] = 'Q';
            runs++; if (memchr (a, 'Q' + 256, n) != a + i) bad++;
            runs++; if (memchr (a, 'Q', i) != 0) bad++;
            a[i] = fill[f];
          }
        for (k = 0; k < 9; k++)
          {
            b = m + 3 * PG - n - 1 - k;
            memcpy (b, a, n + 1);
            runs++; if (strcmp ((char *) a, (char *) b) != 0) bad++;
            for (i = 0; i < n; i++)
              for (d = 0; d < 256; d += 51)
                {
                  int want = sgn ((int) a[i] - d);
                  b[i] = d;
                  runs++; if (sgn (strcmp ((char *) a, (char *) b)) != want) bad++;
                  runs++; if (sgn (strcmp ((char *) b, (char *) a)) != -want) bad++;
                  b[i] = a[i];
                }
          }
      }
  printf ("%ld runs, %ld bad\n", runs, bad);
  return bad != 0;
}
