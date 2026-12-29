/* SPDX-License-Identifier: Zlib */
/* Internal: names src/wchar_io.c for the functions <wchar.h> declares. */
#ifndef PXX_CRTL_WCHAR_IO_H
#define PXX_CRTL_WCHAR_IO_H 1
#include <wchar.h>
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
#endif
