#include <stdio.h>
#include <wchar.h>
#include <locale.h>
#include <errno.h>
int main (void)
{
  char b[64]; int n, k;
  for (k = 0; k < 2; k++)
    {
      printf ("[%ls][%8ls][%-8ls][%.2ls][%lc][%3lc][%S][%C][%ls]\n", L"wide", L"ab", L"cd", L"xyz", L'q', L'r', L"S", L'C', L"");
      printf ("[%s][%c][%ld][%.3ls]\n", "narrow", 'n', 5L, (wchar_t *) 0); printf ("[%.3s][%.6s][%ls]\n", (char *) 0, (char *) 0, (wchar_t *) 0);
      errno = 0; n = snprintf (b, sizeof b, "<%ls|%.3ls|%lc>", L"\u00e9\u20ac", L"\u00e9\u20ac", L'\u20ac'); printf ("%d %d %s\n", n, errno == EILSEQ, n > 0 ? b : "-");
      n = snprintf (b, 4, "%ls", L"longer"); printf ("%d %s\n", n, b);
      if (!setlocale (LC_ALL, "C.UTF-8")) return 1;
    }
  return 0;
}
