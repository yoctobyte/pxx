/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_WCHAR_H
#define PXX_CRTL_WCHAR_H 1

#include <stddef.h>

#ifndef WCHAR_MIN
#define WCHAR_MIN (-2147483647 - 1)
#endif
#ifndef WCHAR_MAX
#define WCHAR_MAX 2147483647
#endif

#ifndef __PXX_WCHAR_T_DEFINED
#define __PXX_WCHAR_T_DEFINED 1
typedef int wchar_t;
#endif
typedef int wint_t;

/* C99 7.24.1: the conversion-state object. Its contents are unspecified and no
   portable code inspects them — what code needs is the TYPE, so it can name a
   parameter. busybox implements its own wcrtomb/mbstowcs and declares them as
   `(char *s, wchar_t wc, mbstate_t *ps)`; without the typedef the parameter
   list mis-parsed and the function body reached IR lowering as a bare integer
   literal ("could not lower AST node (kind 1)"). Laid out like glibc's so a
   sizeof is not wildly wrong. */
typedef struct {
  int __count;
  union { unsigned int __wch; char __wchb[4]; } __value;
} mbstate_t;

#define WEOF (-1)

size_t wcslen(const wchar_t *s);

/* The string and memory family (C99 7.24.4): plain loops over 32-bit units,
   no locale involved. st's selection code (wcschr over worddelimiters) needed
   the first of them. */
size_t   wcsnlen(const wchar_t *s, size_t maxlen);
wchar_t *wcschr(const wchar_t *s, wchar_t c);
wchar_t *wcsrchr(const wchar_t *s, wchar_t c);
int      wcscmp(const wchar_t *a, const wchar_t *b);
int      wcsncmp(const wchar_t *a, const wchar_t *b, size_t n);
wchar_t *wcscpy(wchar_t *d, const wchar_t *s);
wchar_t *wcsncpy(wchar_t *d, const wchar_t *s, size_t n);
wchar_t *wcscat(wchar_t *d, const wchar_t *s);
wchar_t *wcsncat(wchar_t *d, const wchar_t *s, size_t n);
size_t   wcsspn(const wchar_t *s, const wchar_t *accept);
size_t   wcscspn(const wchar_t *s, const wchar_t *reject);
wchar_t *wcspbrk(const wchar_t *s, const wchar_t *accept);
wchar_t *wcsstr(const wchar_t *hay, const wchar_t *needle);
wchar_t *wcsdup(const wchar_t *s);
wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n);
int      wmemcmp(const wchar_t *a, const wchar_t *b, size_t n);
wchar_t *wmemcpy(wchar_t *d, const wchar_t *s, size_t n);
wchar_t *wmemmove(wchar_t *d, const wchar_t *s, size_t n);
wchar_t *wmemset(wchar_t *d, wchar_t c, size_t n);

/* Multibyte conversion and display width in the C locale, which is ASCII:
   bytes 0..127 are their own wide characters and everything above is EILSEQ
   (or -1 for wcwidth). Measured against glibc's C locale: mbrtowc(0xE9) and
   wcrtomb(0xE9) are -1/EILSEQ, wcwidth is 1 for printable ASCII, 0 for L'\0'
   and -1 for controls and for every non-ASCII value (U+00E9, U+4E00). */
size_t mbrtowc(wchar_t *pwc, const char *s, size_t n, mbstate_t *ps);
size_t wcrtomb(char *s, wchar_t wc, mbstate_t *ps);
size_t mbrlen(const char *s, size_t n, mbstate_t *ps);
/* mbstowcs with a state and *src moved on: past the last character
   converted when dst fills, NULL at the terminator (only when dst is
   given, as glibc); (size_t)-1 and EILSEQ on a bad sequence, *src at it */
size_t mbsrtowcs(wchar_t *dst, const char **src, size_t len, mbstate_t *ps);
int mbsinit(const mbstate_t *ps);
wint_t btowc(int c);
int wctob(wint_t c);
int wcwidth(wchar_t wc);
int wcswidth(const wchar_t *s, size_t n);
wint_t towlower(wint_t c);
wint_t towupper(wint_t c);

/* wide stdio, numbers and conversions: src/wchar_io.c */
#include <stdarg.h>
typedef struct _IO_FILE FILE;
struct tm;
int wcscoll(const wchar_t *a, const wchar_t *b);
size_t wcsxfrm(wchar_t *d, const wchar_t *s, size_t n);
wchar_t *wcpcpy(wchar_t *d, const wchar_t *s);
wchar_t *wcpncpy(wchar_t *d, const wchar_t *s, size_t n);
int wcsncasecmp(const wchar_t *a, const wchar_t *b, size_t n);
int wcscasecmp(const wchar_t *a, const wchar_t *b);
wchar_t *wcstok(wchar_t *s, const wchar_t *delim, wchar_t **save);
size_t mbsnrtowcs(wchar_t *d, const char **src, size_t nms, size_t len, mbstate_t *ps);
size_t mbsrtowcs(wchar_t *d, const char **src, size_t len, mbstate_t *ps);
size_t wcsnrtombs(char *d, const wchar_t **src, size_t nwc, size_t len, mbstate_t *ps);
size_t wcsrtombs(char *d, const wchar_t **src, size_t len, mbstate_t *ps);
size_t wcsftime(wchar_t *d, size_t n, const wchar_t *fmt, const struct tm *tm);
int fwide(FILE *f, int mode);
wint_t fputwc(wchar_t c, FILE *f);
wint_t putwc(wchar_t c, FILE *f);
wint_t putwchar(wchar_t c);
int fputws(const wchar_t *s, FILE *f);
wint_t fgetwc(FILE *f);
wint_t getwc(FILE *f);
wint_t getwchar(void);
wchar_t *fgetws(wchar_t *s, int n, FILE *f);
wint_t ungetwc(wint_t c, FILE *f);
int vswprintf(wchar_t *d, size_t n, const wchar_t *fmt, va_list ap);
int vfwprintf(FILE *f, const wchar_t *fmt, va_list ap);
int vwprintf(const wchar_t *fmt, va_list ap);
int swprintf(wchar_t *d, size_t n, const wchar_t *fmt, ...);
int fwprintf(FILE *f, const wchar_t *fmt, ...);
int wprintf(const wchar_t *fmt, ...);
int vfwscanf(FILE *f, const wchar_t *fmt, va_list ap);
int vswscanf(const wchar_t *s, const wchar_t *fmt, va_list ap);
int vwscanf(const wchar_t *fmt, va_list ap);
int fwscanf(FILE *f, const wchar_t *fmt, ...);
int wscanf(const wchar_t *fmt, ...);
int swscanf(const wchar_t *s, const wchar_t *fmt, ...);
long wcstol(const wchar_t *s, wchar_t **end, int base);
unsigned long wcstoul(const wchar_t *s, wchar_t **end, int base);
long long wcstoll(const wchar_t *s, wchar_t **end, int base);
unsigned long long wcstoull(const wchar_t *s, wchar_t **end, int base);
double wcstod(const wchar_t *s, wchar_t **end);
float wcstof(const wchar_t *s, wchar_t **end);
long double wcstold(const wchar_t *s, wchar_t **end);

wchar_t *wmempcpy(wchar_t *dest, const wchar_t *src, size_t n);

#endif
