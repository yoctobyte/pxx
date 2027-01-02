/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_STDLIB_H
#define PXX_CRTL_STDLIB_H 1

#include <stddef.h>

#ifndef NULL
#define NULL 0
#endif

void *malloc(size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *ptr, size_t size);
void *reallocarray(void *ptr, size_t nmemb, size_t size);
void free(void *ptr);
int   posix_memalign(void **out, size_t align, size_t size);
void *aligned_alloc(size_t align, size_t size);
void *valloc(size_t size);

int atoi(const char *s);
long atol(const char *s);
long long atoll(const char *s);
double atof(const char *s);
double strtod(const char *s, char **end);
/* strtod_l: strtod in locale LOC. crtl's locales differ only in LC_CTYPE
   (see <locale.h>), so every one of them reads numbers as C does. The
   parameter is spelled as the struct locale_t names, so this header does
   not need <locale.h>. */
struct __pxx_locale;
double strtod_l(const char *s, char **end, struct __pxx_locale *loc);
/* rpmatch: 1 for a yes answer, 0 for a no, -1 for neither -- in C's terms,
   the only ones crtl has: a leading y/Y or n/N. */
int rpmatch(const char *response);
/* strtold returns a real long double (x87 80-bit on x86-64/i386, binary128
   on aarch64), at double's precision except on x86-64. */
long double strtold(const char *s, char **end);
long strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
long long strtoll(const char *s, char **end, int base);
unsigned long long strtoull(const char *s, char **end, int base);
/* BSD's names for strtoll/strtoull, which glibc also exports (FreeBSD's
   kernel sources call them). feature-crtl-strcasecmp-strtoq-linkable */
long long strtoq(const char *s, char **end, int base);
unsigned long long strtouq(const char *s, char **end, int base);

int abs(int n);
long labs(long n);
long long llabs(long long n);

/* C89 div/ldiv, C99 lldiv. The quotient truncates TOWARD ZERO and the
   remainder takes the sign of the numerator, which is what `/` and `%` already
   do here -- the point of these is that the pair is computed together and the
   struct is what a caller destructures. */
typedef struct { int quot; int rem; } div_t;
typedef struct { long quot; long rem; } ldiv_t;
typedef struct { long long quot; long long rem; } lldiv_t;

div_t div(int num, int den);
ldiv_t ldiv(long num, long den);
lldiv_t lldiv(long long num, long long den);

/* the standard's minimum, and what our generator actually produces */
#ifndef RAND_MAX
/* 31 bits, as glibc/musl/BSD have. Not merely C99's required minimum of 32767:
   real code selects an implementation on this macro and refuses the small one
   -- busybox's awk `#error`s outright. src/stdlib.c has the rest, including why
   the generator had to widen with it. */
#define RAND_MAX 0x7fffffff
#endif

int rand(void);
/* Reentrant rand: the caller holds the state, so no two threads share it.
   Its SEQUENCE is not rand()'s and is not required to be -- 32 bits of seed
   cannot drive rand()'s 64-bit generator. Range is still [0, RAND_MAX]. */
int rand_r(unsigned int *seed);
void srand(unsigned int seed);
/* POSIX random/srandom: the SAME generator as rand/srand, as in glibc, where
   rand() is random(). Range [0, 2^31-1]. The sequence is not glibc's (see
   rand). busybox kconfig's conf.c calls random() for randconfig. */
long random(void);
void srandom(unsigned int seed);
/* initstate/setstate: switch random() to a state table of the caller's (n of
   8, 32, 64, 128 or 256+ bytes picks glibc's generator type); each returns the
   table in use before. dhcpcd's IPv4LL. */
char *initstate(unsigned int seed, char *state, size_t n);
char *setstate(char *state);

/* The POSIX rand48 family: one 48-bit LCG, X' = (a*X + c) mod 2^48, with
   a = 0x5DEECE66D and c = 0xB until lcong48 changes them. Deterministic and
   identical to glibc for a given seed. The *rand48(xsubi) forms keep X in the
   caller's array (xsubi[0] is the low 16 bits) but share a and c. */
double drand48(void);
double erand48(unsigned short xsubi[3]);
long lrand48(void);
long nrand48(unsigned short xsubi[3]);
long mrand48(void);
long jrand48(unsigned short xsubi[3]);
void srand48(long seedval);
unsigned short *seed48(unsigned short seed16v[3]);
void lcong48(unsigned short param[7]);

/* mkstemp/mkdtemp: the trailing XXXXXX is replaced and the name is claimed by
   an O_EXCL create (or a mkdir), so the exclusion comes from the syscall, not
   from the quality of the guess. The digits come from the clock and the pid —
   NOT a CSPRNG, and not claimed to be one. Mode 0600 / 0700, per POSIX. */
int mkstemp(char *tmpl);
/* mktemp(3) is DEPRECATED and returns a name it did not claim; on failure it
   empties the template, so test tmpl[0], not the pointer. */
char *mktemp(char *tmpl);
int mkostemp(char *tmpl, int flags);
/* the XXXXXX followed by a suffix of suffixlen bytes, kept */
int mkstemps(char *tmpl, int suffixlen);
int mkostemps(char *tmpl, int suffixlen, int flags);
char *mkdtemp(char *tmpl);

char *getenv(const char *name);
/* GNU: getenv, but NULL in a set-user/group-ID process. */
char *secure_getenv(const char *name);
/* BSD/GNU: the 1, 5 and 15 minute load averages (Linux /proc/loadavg). */
int getloadavg(double loadavg[], int nelem);

/* Environment write side. These mutate the SAME buffer getenv() reads, so a C
   program sees its own writes. NOTE they do not reach the Pascal RTL's spawn
   path (a separate buffer) — safe today only because crtl exposes no spawn
   surface at all; see the standing constraint at the definition in stdlib.c. */
int setenv(const char *name, const char *value, int overwrite);
int unsetenv(const char *name);
int clearenv(void);
int putenv(char *string);

/* Allocating string duplicates. strndup always NUL-terminates, even when the
   source is longer than n — that is the point of it. */
char *strdup(const char *s);
char *strndup(const char *s, size_t n);
char *realpath(const char *path, char *resolved);
/* system() runs `/bin/sh -c command' and returns the raw wait status (use
   WEXITSTATUS); system(NULL) reports whether /bin/sh is executable. See
   src/stdlib.c -- this runtime used to have no command processor and now does. */
int system(const char *command);

void qsort(void *base, size_t nmemb, size_t size, int (*cmp)(const void *, const void *));
/* GNU qsort_r: the comparator's THIRD argument is `arg' (BSD's differs). */
void qsort_r(void *base, size_t nmemb, size_t size,
             int (*cmp)(const void *, const void *, void *), void *arg);
void *bsearch(const void *key, const void *base, size_t nmemb, size_t size, int (*cmp)(const void *, const void *));

void abort(void);
void exit(int status);
void _Exit(int status);
int atexit(void (*func)(void));
#ifdef __PXX_SYSTEM_STDLIB__
/* --system-libs: glibc keeps atexit in libc_nonshared.a, not in libc.so, so
 * it cannot be imported. It is __cxa_atexit with no argument and no DSO
 * handle, exactly as libc_nonshared.a writes it (a pxx executable is the
 * main program: handle 0). bug-c-system-libs-atexit-is-not-in-libc-so */
int __cxa_atexit(void (*func)(void *), void *arg, void *dso);
static int __pxx_sys_atexit(void (*func)(void)) {
  return __cxa_atexit((void (*)(void *))func, (void *)0, (void *)0);
}
#define atexit(func) __pxx_sys_atexit(func)
#endif

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1

/* 6 under C.UTF-8 (glibc's value: it allows the 5- and 6-byte forms), 1 in
   the C locale. Not a constant expression, as in glibc. */
extern int __crtl_ctype_utf8;
int __crtl_utf8(void);
size_t __ctype_get_mb_cur_max(void);
int __crtl_thread_locale(int k);
int __crtl_u8dec(wchar_t *pwc, const char *s, size_t n);
int __crtl_u8enc(char *s, wchar_t wc);
#ifdef __PXX_SYSTEM_STDLIB__
/* --system-libs: the C library's own, as glibc's <stdlib.h> spells it; crtl's
   __crtl_utf8 is not linked then (libarchive's archive_string.c, built for
   cmake: an undefined reference) */
#define MB_CUR_MAX (__ctype_get_mb_cur_max())
#else
#define MB_CUR_MAX ((size_t)(__crtl_utf8() ? 6 : 1))
#endif

/* Multibyte <-> wide in the C locale, which is ASCII (the same rule as
   <wchar.h>'s mbrtowc): bytes 0..127 are their own wide characters, anything
   above is an error (-1). All stateless, so a NULL string answers 0. libX11's
   lcUTF8/lcGenConv call these. */
int mblen(const char *s, size_t n);
int mbtowc(wchar_t *pwc, const char *s, size_t n);
int wctomb(char *s, wchar_t wc);
size_t mbstowcs(wchar_t *dst, const char *src, size_t n);
size_t wcstombs(char *dst, const wchar_t *src, size_t n);

float strtof(const char *s, char **end);

/* glibc 2.36's arc4random family, on getentropy(): expat seeds its hash salt
   with arc4random_buf when configure finds it. */
unsigned int arc4random(void);
void arc4random_buf(void *buf, size_t n);
unsigned int arc4random_uniform(unsigned int upper);

/* glibc's reentrant random: fontconfig keeps its own state in a struct
   random_data. glibc's algorithm and state layout (TYPE_0..TYPE_4 by state
   size, under 8 bytes is EINVAL), so a seed gives glibc's sequence. */
struct random_data {
  int *fptr;
  int *rptr;
  int *state;
  int rand_type;
  int rand_deg;
  int rand_sep;
  int *end_ptr;
};
int random_r(struct random_data *buf, int *result);
int srandom_r(unsigned int seed, struct random_data *buf);
int initstate_r(unsigned int seed, char *statebuf, size_t statelen, struct random_data *buf);
int setstate_r(char *statebuf, struct random_data *buf);

/* gcc bit-scan builtins, renamed by the C frontend (__builtin_clz ->
 * __pxx_builtin_clz32, ...): cfront has no intrinsic lowering for them yet, so
 * they resolve to these plain-C loops via the normal crtl auto-pull.
 *
 * clz/ctz/popcount are undefined for a zero argument, exactly like the gcc
 * builtins. ffs and parity are NOT -- gcc defines both at zero (0 and 0), so
 * they are written to answer it rather than routed through ctz/popcount. */
#if defined(__PXX_SYSTEM_STDLIB__)
/* the host libc is linked and stdlib.c is not: private copies of the bodies */
#define __PXX_BI_SC static
#include <pxx/bitbuiltins.h>
#undef __PXX_BI_SC
#else
int __pxx_builtin_clz32(unsigned int x);
int __pxx_builtin_clz64(unsigned long long x);
int __pxx_builtin_ctz32(unsigned int x);
int __pxx_builtin_ctz64(unsigned long long x);
int __pxx_builtin_popcount32(unsigned int x);
int __pxx_builtin_popcount64(unsigned long long x);
int __pxx_builtin_ffs32(unsigned int x);
int __pxx_builtin_ffs64(unsigned long long x);
int __pxx_builtin_parity32(unsigned int x);
int __pxx_builtin_parity64(unsigned long long x);
unsigned short __pxx_builtin_bswap16(unsigned short x);
unsigned int __pxx_builtin_bswap32(unsigned int x);
unsigned long long __pxx_builtin_bswap64(unsigned long long x);
#endif

/* ---- pseudo-terminals ------------------------------------------------------
 *
 * Declared HERE, not in a <pty.h>, because that is where glibc puts them and
 * where callers include them from -- busybox's libbb/getpty.c calls ptsname_r
 * with <stdlib.h> in scope and no guard, since include/platform.h defines
 * HAVE_PTSNAME_R to 1 by default for a glibc-shaped libc and nothing undefines
 * it. A <pty.h> would compile and would not be found by that include.
 * (openpty/forkpty ARE <pty.h> functions and are not implemented here.)
 *
 * ptsname_r RETURNS THE ERROR NUMBER, NOT -1, and sets errno as well. Measured
 * against glibc rather than recalled, because the two conventions are easy to
 * mix up and both "look right" at a call site that only tests for zero:
 *
 *   ptsname_r ok          rc=0   errno=0
 *   ptsname_r small buf   rc=34  errno=34   (ERANGE)
 *   ptsname_r non-pty fd  rc=25  errno=25   (ENOTTY)
 *
 * feature-c-crtl-has-no-pty-family-at-all */
int posix_openpt(int flags);
int grantpt(int fd);
int unlockpt(int fd);
int ptsname_r(int fd, char *buf, size_t buflen);
char *ptsname(int fd);

/* quick_exit(3) runs the at_quick_exit handlers and nothing else */
int at_quick_exit(void (*func)(void));
void quick_exit(int status) __attribute__((noreturn));
long a64l(const char *s);
char *l64a(long n);
int getsubopt(char **optionp, char *const *tokens, char **valuep);
char *gcvt(double x, int ndigit, char *buf);
char *ecvt(double x, int ndigit, int *decpt, int *sign);
char *fcvt(double x, int ndigit, int *decpt, int *sign);
char *canonicalize_file_name(const char *path);

#endif
