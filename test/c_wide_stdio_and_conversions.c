/* swprintf, wcstol, wcstok, mbsrtowcs, fgetws, wcsftime and the rest of <wchar.h>; rint in every rounding direction */
#include <stdio.h>
#include <wchar.h>
#include <wctype.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <time.h>
#include <errno.h>
#include <math.h>
#include <fenv.h>
static void out(const wchar_t *w) { for (; *w; w++) if (*w < 128) putchar(*w); else printf("<%x>", (unsigned)*w); putchar('\n'); }
int main(void) {
  wchar_t w[64], *e, *sv, b[32];
  char m[64];
  int n = 0, r, i;
  setlocale(LC_ALL, "C.UTF-8");
  r = swprintf(w, 64, L"%d|%-6ls|%6s|%.2ls|%c%lc%n", -5, L"\u00e9b", "h\u00e9", L"xyz", 'q', L'\u20ac', &n); out(w); printf("%d %d\n", r, n);
  r = swprintf(w, 64, L"%05d|%+.3f|%-8x|%#llo|%zu|%5.1e|%s|%%|%*d|%-*d|", 42, 2.5, 255, 8ll, (size_t)9, 12345.678, "abc", 6, 7, 5, 8); out(w); printf("%d\n", r);
  r = swprintf(w, 64, L"%hhd %hd %lld %u %.0f %Lf %p", 300, 70000, 123456789012LL, 4000000000u, 2.5, 1.5L, (void *)0x10); out(w);
  printf("%d\n", swprintf(w, 4, L"%d", 12345)); w[3] = 0; out(w); printf("%d\n", swprintf(w, 64, L"%400d", 1));
  printf("%ld ", wcstol(L"  -12x", &e, 10)); out(e); printf("%lu ", wcstoul(L"0x1Fg", &e, 0)); out(e); printf("%g ", wcstod(L"3.5e2,", &e)); out(e); printf("%lld ", wcstoll(L"zz", &e, 10)); out(e); printf("%.2f %.2Lf\n", wcstof(L"1.25", 0), wcstold(L"-2.5", 0));
  wcscpy(w, L",a,,b;c"); for (wchar_t *t = wcstok(w, L",;", &sv); t; t = wcstok(0, L",;", &sv)) out(t);
  const char *s = "a\xc3\xa9z"; mbstate_t st; memset(&st, 0, sizeof st); n = (int)mbsrtowcs(b, &s, 32, &st); printf("%d %d ", n, s == 0); out(b); const wchar_t *ws = b; n = (int)wcsrtombs(m, &ws, 64, 0); printf("%d ", n); printf("%s %d\n", m, ws == 0); ws = b; n = (int)wcsnrtombs(m, &ws, 2, 64, 0); printf("%d ", n); printf("%d\n", (int)(ws - b)); s = "abc"; printf("%zu\n", mbsrtowcs(0, &s, 0, 0));
  printf("%d %d %d\n", wcscasecmp(L"\u00c9a", L"\u00e9A"), wcsncasecmp(L"abX", L"ABy", 2), wcscoll(L"a", L"b") < 0); printf("%zu %d\n", wcsxfrm(w, L"hello", 3), (int)(wcpcpy(w, L"abc") - w)); printf("%d\n", (int)(wcpncpy(w, L"ab", 5) - w));
  struct tm tm = { .tm_year = 124, .tm_mon = 1, .tm_mday = 29 }; printf("%zu ", wcsftime(w, 64, L"%Y-%m-%d \u00e9", &tm)); out(w); printf("%zu\n", wcsftime(w, 4, L"%Y-%m-%d", &tm));
  printf("%d %x\n", (int)towctrans('a', wctrans("toupper")), (unsigned)towctrans(L'\u00c9', wctrans("tolower")));
  FILE *f = tmpfile(); fwprintf(f, L"%ls %d\n", L"\u00e9t\u00e9", 7); fputws(L"l2\n", f); fputwc(L'\u20ac', f); rewind(f); fgetws(w, 64, f); out(w); wint_t c = fgetwc(f); printf("%x ", (unsigned)c); ungetwc(L'\u20ac', f); printf("%x ", (unsigned)fgetwc(f)); fgetws(w, 64, f); out(w); c = fgetwc(f); printf("%x ", (unsigned)c); printf("%d\n", fgetwc(f) == WEOF); fclose(f);
  r = swscanf(L"12 abc 3.5 x\u00e9", L"%d %ls %lf %s", &i, w, &(double){ 0 }, m); printf("%d %d %s ", r, i, m); out(w);
  static const int md[] = { FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO, FE_TONEAREST }; volatile double v[] = { 2.1, -2.1, 2.5, 3.0 }; double q[4]; long l[4];
  for (i = 0; i < 4; i++) { fesetround(md[i]); for (r = 0; r < 4; r++) { q[r] = rint(v[r]); l[r] = lrint(v[r]); } fesetround(FE_TONEAREST); for (r = 0; r < 4; r++) printf("%.1f %ld ", q[r], l[r]); puts(""); }
  return 0;
}
