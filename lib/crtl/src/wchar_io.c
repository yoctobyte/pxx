/* SPDX-License-Identifier: Zlib */
/*
 * The part of <wchar.h> that needs stdio, strtod and strftime: wide printf and
 * scanf, wide character I/O, the wcsto* family, wcsftime, the restartable
 * string conversions. Apart from wchar.c, so that a program that only wants
 * wcslen does not carry it. feature-crtl-wide-stdio
 *
 * A stream has no orientation here: wide output is written as the locale's
 * multibyte characters and may be mixed with byte output.
 */
#include <wchar_io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <time.h>
#include <wctype.h>

/* ---- strings ------------------------------------------------------------- */

int wcscoll(const wchar_t *a, const wchar_t *b) { return wcscmp(a, b); }

size_t wcsxfrm(wchar_t *d, const wchar_t *s, size_t n)
{
  size_t len = wcslen(s);
  if (n) {
    size_t k = len < n ? len : n - 1;
    wmemcpy(d, s, k);
    d[k] = 0;
  }
  return len;
}

wchar_t *wcpcpy(wchar_t *d, const wchar_t *s)
{
  while ((*d = *s)) { d++; s++; }
  return d;
}

wchar_t *wcpncpy(wchar_t *d, const wchar_t *s, size_t n)
{
  size_t len = wcsnlen(s, n);
  wcsncpy(d, s, n);
  return d + len;
}

int wcsncasecmp(const wchar_t *a, const wchar_t *b, size_t n)
{
  for (; n; n--, a++, b++) {
    wint_t x = towlower(*a), y = towlower(*b);
    if (x != y) return x < y ? -1 : 1;
    if (!x) return 0;
  }
  return 0;
}

int wcscasecmp(const wchar_t *a, const wchar_t *b) { return wcsncasecmp(a, b, (size_t)-1); }

wchar_t *wcstok(wchar_t *s, const wchar_t *delim, wchar_t **save)
{
  wchar_t *e;
  if (!s) s = *save;
  if (!s) return 0;
  s += wcsspn(s, delim);
  if (!*s) { *save = 0; return 0; }
  e = s + wcscspn(s, delim);
  if (*e) { *e = 0; *save = e + 1; } else *save = 0;
  return s;
}

size_t mbsnrtowcs(wchar_t *d, const char **src, size_t nms, size_t len, mbstate_t *ps)
{
  static mbstate_t own;
  const char *s = *src;
  size_t n = 0, r;
  wchar_t wc;
  if (!ps) ps = &own;
  while (!d || n < len) {
    if (nms == 0) break;
    r = mbrtowc(&wc, s, nms, ps);
    if (r == (size_t)-1) { if (d) *src = s; return r; }
    if (r == (size_t)-2) { s += nms; break; }
    if (d) d[n] = wc;
    if (r == 0) { if (d) *src = 0; return n; }
    n++;
    s += r;
    nms -= r;
  }
  if (d) *src = s;
  return n;
}

size_t mbsrtowcs(wchar_t *d, const char **src, size_t len, mbstate_t *ps)
{
  static mbstate_t own;
  return mbsnrtowcs(d, src, strlen(*src) + 1, len, ps ? ps : &own);
}

size_t wcsnrtombs(char *d, const wchar_t **src, size_t nwc, size_t len, mbstate_t *ps)
{
  const wchar_t *s = *src;
  size_t n = 0, r, i;
  char b[8];
  for (; nwc; nwc--, s++) {
    r = wcrtomb(b, *s, ps);
    if (r == (size_t)-1) { if (d) *src = s; return r; }
    if (d && n + r > len) break;
    if (d) for (i = 0; i < r; i++) d[n + i] = b[i];
    if (!*s) { if (d) *src = 0; return n; }
    n += r;
  }
  if (d) *src = s;
  return n;
}

size_t wcsrtombs(char *d, const wchar_t **src, size_t len, mbstate_t *ps)
{
  return wcsnrtombs(d, src, (size_t)-1, len, ps);
}

/* a malloc'd multibyte copy, 0 with errno set when there is none */
static char *wio_mb(const wchar_t *w)
{
  const wchar_t *p = w;
  size_t n = wcsrtombs(0, &p, 0, 0);
  char *s;
  if (n == (size_t)-1) return 0;
  s = malloc(n + 1);
  p = w;
  if (s) wcsrtombs(s, &p, n + 1, 0);
  return s;
}

/* ---- numbers: the ASCII run in front, converted by the byte functions ----- */

static char *wio_num(const wchar_t *s, char *buf, size_t cap, size_t *skip)
{
  size_t i = 0, n = 0;
  char *p = buf;
  while (iswspace(s[i])) i++;
  *skip = i;
  s += i;
  while ((s[n] >= '0' && s[n] <= '9') || (s[n] >= 'a' && s[n] <= 'z') || (s[n] >= 'A' && s[n] <= 'Z') ||
         s[n] == '+' || s[n] == '-' || s[n] == '.' || s[n] == '_' || s[n] == '(' || s[n] == ')') n++;
  if (n >= cap) p = malloc(n + 1);
  if (!p) return 0;
  for (i = 0; i < n; i++) p[i] = (char)s[i];
  p[n] = 0;
  return p;
}

#define WIO_NUM(type, name, params, call)                              \
type name params                                                      \
{                                                                     \
  char buf[80], *e, *p;                                               \
  size_t skip;                                                        \
  type r;                                                             \
  p = wio_num(s, buf, sizeof buf, &skip);                             \
  if (!p) return 0;                                                   \
  r = call;                                                           \
  if (end) *end = (wchar_t *)(e == p ? s : s + skip + (e - p));       \
  if (p != buf) free(p);                                              \
  return r;                                                           \
}

WIO_NUM(long, wcstol, (const wchar_t *s, wchar_t **end, int base), strtol(p, &e, base))
WIO_NUM(unsigned long, wcstoul, (const wchar_t *s, wchar_t **end, int base), strtoul(p, &e, base))
WIO_NUM(long long, wcstoll, (const wchar_t *s, wchar_t **end, int base), strtoll(p, &e, base))
WIO_NUM(unsigned long long, wcstoull, (const wchar_t *s, wchar_t **end, int base), strtoull(p, &e, base))
WIO_NUM(double, wcstod, (const wchar_t *s, wchar_t **end), strtod(p, &e))
WIO_NUM(float, wcstof, (const wchar_t *s, wchar_t **end), strtof(p, &e))
WIO_NUM(long double, wcstold, (const wchar_t *s, wchar_t **end), strtold(p, &e))

size_t wcsftime(wchar_t *d, size_t n, const wchar_t *fmt, const struct tm *tm)
{
  char *f = wio_mb(fmt), *b;
  const char *q;
  size_t r = 0;
  if (!f) return 0;
  b = malloc(n * 6 + 1);
  if (b && n && strftime(b, n * 6 + 1, f, tm)) {
    q = b;
    r = mbsrtowcs(d, &q, n, 0);
    if (r == (size_t)-1 || q) r = 0;       /* did not fit */
  }
  free(b);
  free(f);
  return r;
}

/* ---- characters ---------------------------------------------------------- */

int fwide(FILE *f, int mode) { (void)f; return mode < 0 ? -1 : mode > 0; }

wint_t fputwc(wchar_t c, FILE *f)
{
  char b[8];
  size_t r = wcrtomb(b, c, 0);
  if (r == (size_t)-1 || fwrite(b, 1, r, f) != r) return WEOF;
  return c;
}

wint_t putwc(wchar_t c, FILE *f) { return fputwc(c, f); }
wint_t putwchar(wchar_t c) { return fputwc(c, stdout); }

int fputws(const wchar_t *s, FILE *f)
{
  for (; *s; s++) if (fputwc(*s, f) == WEOF) return -1;
  return 1;
}

wint_t fgetwc(FILE *f)
{
  mbstate_t st;
  wchar_t wc;
  size_t r;
  int c;
  char b;
  memset(&st, 0, sizeof st);
  for (;;) {
    c = fgetc(f);
    if (c == EOF) {
      if (!mbsinit(&st)) errno = EILSEQ;
      return WEOF;
    }
    b = (char)c;
    r = mbrtowc(&wc, &b, 1, &st);
    if (r == (size_t)-1) return WEOF;
    if (r != (size_t)-2) return r ? wc : 0;
  }
}

wint_t getwc(FILE *f) { return fgetwc(f); }
wint_t getwchar(void) { return fgetwc(stdin); }

wchar_t *fgetws(wchar_t *s, int n, FILE *f)
{
  int i = 0;
  wint_t c;
  if (n <= 0) return 0;
  while (i < n - 1) {
    c = fgetwc(f);
    if (c == WEOF) { if (i == 0 || ferror(f)) return 0; break; }
    s[i++] = c;
    if (c == '\n') break;
  }
  s[i] = 0;
  return s;
}

wint_t ungetwc(wint_t c, FILE *f)
{
  char b[8];
  size_t r;
  if (c == WEOF) return WEOF;
  r = wcrtomb(b, c, 0);
  if (r == (size_t)-1) return WEOF;
  while (r) if (ungetc((unsigned char)b[--r], f) == EOF) return WEOF;
  return c;
}

/* ---- printf: numbers by snprintf, one conversion at a time; text here,
        because width and precision count wide characters ------------------- */

struct wio_out { wchar_t *d; size_t cap, n; int grow, fail; };

static void wio_put(struct wio_out *o, wchar_t c)
{
  if (o->grow && o->n >= o->cap) {
    size_t cap = o->cap * 2 + 256;
    wchar_t *d = realloc(o->d, cap * sizeof *d);
    if (!d) { o->fail = 1; return; }
    o->d = d;
    o->cap = cap;
  }
  if (o->n < o->cap) o->d[o->n] = c;
  o->n++;
}

static void wio_pad(struct wio_out *o, long n) { while (n-- > 0) wio_put(o, ' '); }

static void wio_text(struct wio_out *o, const wchar_t *w, size_t n, int left, int width)
{
  size_t i;
  if (!left) wio_pad(o, (long)width - (long)n);
  for (i = 0; i < n; i++) wio_put(o, w[i]);
  if (left) wio_pad(o, (long)width - (long)n);
}

#define WIO_EMIT(v) do {                                               \
    r = snprintf(buf, sizeof buf, spec, width, prec, v);               \
    if (r >= (int)sizeof buf) {                                        \
      p = malloc((size_t)r + 1);                                       \
      if (!p) { o->fail = 1; return; }                                 \
      snprintf(p, (size_t)r + 1, spec, width, prec, v);                \
    }                                                                  \
  } while (0)

static void wio_format(struct wio_out *o, const wchar_t *f, va_list ap)
{
  while (*f && !o->fail) {
    char spec[24], buf[128], *p = buf;
    int ns = 0, left = 0, width = 0, prec = -1, lng = 0, sh = 0, big = 0, r, i;
    wchar_t k;
    if (*f != '%') { wio_put(o, *f++); continue; }
    f++;
    spec[ns++] = '%';
    for (;; f++) {
      if (*f == '-') left = 1;
      else if (*f != '0' && *f != '+' && *f != ' ' && *f != '#' && *f != '\'') break;
      if (ns < 8) spec[ns++] = (char)*f;
    }
    if (*f == '*') { width = va_arg(ap, int); f++; }
    else while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
    if (width < 0) { left = 1; width = -width; spec[ns++] = '-'; }
    if (*f == '.') {
      f++;
      prec = 0;
      if (*f == '*') { prec = va_arg(ap, int); f++; }
      else while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0');
    }
    spec[ns++] = '*'; spec[ns++] = '.'; spec[ns++] = '*';
    for (;; f++) {
      if (*f == 'l') lng++;
      else if (*f == 'h') sh++;
      else if (*f == 'j' || *f == 'q') lng = 2;
      else if (*f == 'z' || *f == 't') lng = sizeof(size_t) > sizeof(int);
      else if (*f == 'L') { big = 1; lng = 2; }
      else break;
    }
    k = *f;
    if (!k) { o->fail = 1; errno = EINVAL; return; }
    f++;
    if (k == 'S') { k = 's'; lng = 1; }
    if (k == 'C') { k = 'c'; lng = 1; }
    switch (k) {
    case '%':
      wio_put(o, '%');
      continue;
    case 'c': {
      wchar_t c = lng ? (wchar_t)va_arg(ap, wint_t) : (wchar_t)btowc((unsigned char)va_arg(ap, int));
      wio_text(o, &c, 1, left, width);
      continue;
    }
    case 's':
      if (lng) {
        const wchar_t *w = va_arg(ap, const wchar_t *);
        if (!w) w = prec >= 0 && prec < 6 ? L"" : L"(null)";
        wio_text(o, w, prec >= 0 ? wcsnlen(w, prec) : wcslen(w), left, width);
      } else {
        const char *s = va_arg(ap, const char *), *q;
        wchar_t c;
        mbstate_t st;
        size_t n = 0, m;
        if (!s) s = prec >= 0 && prec < 6 ? "" : "(null)";
        memset(&st, 0, sizeof st);
        for (q = s; prec < 0 || n < (size_t)prec; q += m, n++) {
          m = strnlen(q, 6);                     /* not past the terminator */
          m = mbrtowc(&c, q, m < 6 ? m + 1 : 6, &st);
          if (m == 0) break;
          if (m >= (size_t)-2) { o->fail = 1; errno = EILSEQ; return; }
        }
        if (!left) wio_pad(o, (long)width - (long)n);
        for (i = 0; (size_t)i < n; i++) { m = strnlen(s, 6); s += mbrtowc(&c, s, m < 6 ? m + 1 : 6, &st); wio_put(o, c); }
        if (left) wio_pad(o, (long)width - (long)n);
      }
      continue;
    case 'n': {
      void *np = va_arg(ap, void *);
      if (lng >= 2) *(long long *)np = (long long)o->n;
      else if (lng) *(long *)np = (long)o->n;
      else if (sh >= 2) *(signed char *)np = (signed char)o->n;
      else if (sh) *(short *)np = (short)o->n;
      else *(int *)np = (int)o->n;
      continue;
    }
    case 'd': case 'i': case 'u': case 'x': case 'X': case 'o':
      for (i = 0; i < lng && i < 2; i++) spec[ns++] = 'l';
      if (!lng) for (i = 0; i < sh && i < 2; i++) spec[ns++] = 'h';
      spec[ns++] = (char)k; spec[ns] = 0;
      if (lng >= 2) { long long v = va_arg(ap, long long); WIO_EMIT(v); }
      else if (lng) { long v = va_arg(ap, long); WIO_EMIT(v); }
      else { int v = va_arg(ap, int); WIO_EMIT(v); }
      break;
    case 'p': {
      void *v = va_arg(ap, void *);
      spec[ns++] = 'p'; spec[ns] = 0;
      WIO_EMIT(v);
      break;
    }
    case 'e': case 'E': case 'f': case 'F': case 'g': case 'G': case 'a': case 'A':
      if (big) spec[ns++] = 'L';
      spec[ns++] = (char)k; spec[ns] = 0;
      if (big) { long double v = va_arg(ap, long double); WIO_EMIT(v); }
      else { double v = va_arg(ap, double); WIO_EMIT(v); }
      break;
    default:
      o->fail = 1; errno = EINVAL;
      return;
    }
    for (i = 0; i < r; i++) wio_put(o, (wchar_t)(unsigned char)p[i]);
    if (p != buf) free(p);
  }
}

int vswprintf(wchar_t *d, size_t n, const wchar_t *fmt, va_list ap)
{
  struct wio_out o = { d, n, 0, 0, 0 };
  wio_format(&o, fmt, ap);
  if (n) d[o.n < n ? o.n : n - 1] = 0;
  return o.fail || o.n >= n ? -1 : (int)o.n;       /* C99: too long is an error */
}

int vfwprintf(FILE *f, const wchar_t *fmt, va_list ap)
{
  struct wio_out o = { 0, 0, 0, 1, 0 };
  size_t i;
  int r;
  wio_format(&o, fmt, ap);
  r = o.fail ? -1 : (int)o.n;
  for (i = 0; r >= 0 && i < o.n; i++) if (fputwc(o.d[i], f) == WEOF) r = -1;
  free(o.d);
  return r;
}

int vwprintf(const wchar_t *fmt, va_list ap) { return vfwprintf(stdout, fmt, ap); }

int swprintf(wchar_t *d, size_t n, const wchar_t *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vswprintf(d, n, fmt, ap);
  va_end(ap);
  return r;
}

int fwprintf(FILE *f, const wchar_t *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfwprintf(f, fmt, ap);
  va_end(ap);
  return r;
}

int wprintf(const wchar_t *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfwprintf(stdout, fmt, ap);
  va_end(ap);
  return r;
}

/* ---- scanf: the byte functions over multibyte copies (so %n and a field
        width count bytes, which only differs outside ASCII) ---------------- */

int vfwscanf(FILE *f, const wchar_t *fmt, va_list ap)
{
  char *m = wio_mb(fmt);
  int r;
  if (!m) return EOF;
  r = vfscanf(f, m, ap);
  free(m);
  return r;
}

int vswscanf(const wchar_t *s, const wchar_t *fmt, va_list ap)
{
  char *m = wio_mb(fmt), *t = wio_mb(s);
  int r = m && t ? vsscanf(t, m, ap) : EOF;
  free(m);
  free(t);
  return r;
}

int vwscanf(const wchar_t *fmt, va_list ap) { return vfwscanf(stdin, fmt, ap); }

int fwscanf(FILE *f, const wchar_t *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfwscanf(f, fmt, ap);
  va_end(ap);
  return r;
}

int wscanf(const wchar_t *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfwscanf(stdin, fmt, ap);
  va_end(ap);
  return r;
}

int swscanf(const wchar_t *s, const wchar_t *fmt, ...)
{
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vswscanf(s, fmt, ap);
  va_end(ap);
  return r;
}
