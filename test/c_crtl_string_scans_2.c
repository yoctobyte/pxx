/* strnlen, strncmp, strcpy, stpcpy, strcat, strchr, strrchr, strchrnul,
   memrchr and rawmemchr by words, against plain loops: every start offset and
   length, the text ending at the last byte before an unreadable page.
   perf-crtl-string-scans-went-one-byte-at-a-time */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#ifndef PG
#define PG 65536
#endif
static int sgn (int x) { return (x > 0) - (x < 0); }
static const char *chr (const char *s, int c, int last, int nul)
{
  const char *r = 0;
  for (;; s++)
    {
      if (*s == (char) c) { r = s; if (!last) return r; }
      if (!*s) return r || !nul ? r : s;
    }
}
int main (void)
{
  static const unsigned char fill[] = { 1, 0x80, 0xff, 0x7f, 'a' };
  unsigned char *m = mmap (0, 4 * PG, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  char *a, *b, d[128];
  long runs = 0, bad = 0;
  int n, i, j, k, f, c;
  if (m == MAP_FAILED || mprotect (m + PG, PG, PROT_NONE) || mprotect (m + 3 * PG, PG, PROT_NONE)) return 2;
  #define CK(x) do { runs++; if (!(x)) { if (!bad++) printf ("line %d n %d i %d f %d\n", __LINE__, n, i, f); } } while (0)
  for (f = 0; f < 5; f++)
    for (n = 0; n < 40; n++)
      {
        a = (char *) m + PG - n - 1; i = 0;
        memset (a, fill[f], n); a[n] = 0;
        if ((unsigned char *) a > m) a[-1] = 'Q';
        for (i = 0; i <= n + 1; i++) CK (strnlen (a, i) == (size_t) (i < n ? i : n));
        CK (strnlen (a, (size_t) -1) == (size_t) n);
        for (i = 0; i <= n; i++)
          for (j = i; j <= n; j += 5)
            {
              if (i < n) a[i] = 'Q';
              if (j < n) a[j] = 'Q';
              for (c = 0; c < 4; c++)
                {
                  int w = c == 0 ? 'Q' : c == 1 ? 0 : c == 2 ? fill[f] : (fill[f] ^ 0x81) + 256;
                  CK (strchr (a, w) == chr (a, w, 0, 0));
                  CK (strrchr (a, w) == chr (a, w, 1, 0));
                  CK (strchrnul (a, w) == chr (a, w, 0, 1));
                  CK (memrchr (a, w, n + 1) == chr (a, w, 1, 0));
                }
              if (i < n) CK (rawmemchr (a, 'Q') == a + i);
              CK (memrchr (a, 'Q', i) == 0);
              if (i < n) a[i] = fill[f];
              if (j < n) a[j] = fill[f];
            }
        for (k = 0; k < 9; k++)
          {
            i = k;
            memset (d, '#', sizeof d);
            CK (strcpy (d + k, a) == d + k && memcmp (d + k, a, n + 1) == 0 && d[k + n + 1] == '#' && (k == 0 || d[k - 1] == '#'));
            memset (d, '#', sizeof d);
            CK (stpcpy (d + k, a) == d + k + n && memcmp (d + k, a, n + 1) == 0 && d[k + n + 1] == '#');
            strcpy (d, "12345678" + k % 9);
            CK (strcat (d, a) == d && memcmp (d, "12345678" + k % 9, 8 - k % 9) == 0 && memcmp (d + 8 - k % 9, a, n + 1) == 0);
            b = (char *) m + 3 * PG - n - 1 - k;
            memcpy (b, a, n + 1);
            for (i = 0; i < n; i++)
              for (c = 0; c < 256; c += 85)
                {
                  int want = sgn ((int) (unsigned char) a[i] - c);
                  b[i] = c;
                  CK (sgn (strncmp (a, b, n)) == want);
                  CK (sgn (strncmp (b, a, i + 1)) == -want);
                  CK (strncmp (a, b, i) == 0);
                  CK (sgn (strncmp (a, b, (size_t) -1)) == want);
                  b[i] = a[i];
                }
          }
      }
  printf ("%ld runs, %ld bad\n", runs, bad);
  return bad != 0;
}
