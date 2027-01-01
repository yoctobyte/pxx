/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_STRING_H
#define PXX_CRTL_STRING_H 1

#include <stddef.h>

void *memcpy(void *dest, const void *src, size_t n);
void *memmove(void *dest, const void *src, size_t n);
void *memset(void *s, int c, size_t n);
int memcmp(const void *s1, const void *s2, size_t n);

size_t strlen(const char *s);
/* POSIX: stops at maxlen, so a non-terminated fixed-width field is safe. */
size_t strnlen(const char *s, size_t maxlen);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strcpy(char *dest, const char *src);
char *strncpy(char *dest, const char *src, size_t n);
char *strcat(char *dest, const char *src);
char *strncat(char *dest, const char *src, size_t n);
/* BSD's bounded copies (glibc 2.38+ has them too, which is why dropbear's
   configure says HAVE_STRLCPY on this host). Both return the length of the
   string they TRIED to create, so `ret >= size' means truncated. */
size_t strlcpy(char *dst, const char *src, size_t size);
size_t strlcat(char *dst, const char *src, size_t size);
/* memset that the compiler may not delete as a dead store: for wiping keys
   and passwords (dropbear's m_burn). */
void explicit_bzero(void *s, size_t n);
/* C23's spelling of the same guarantee, any byte value, returns s (dhcpcd's
   auth.c wipes its keys with it; glibc 2.43 has it, so configure assumes it). */
void *memset_explicit(void *s, int c, size_t n);
char *strchr(const char *s, int c);

/* The assumed-libc batch (feature-crtl-libc-gap-batch-2026-08). stpcpy returns
   the destination's NUL, not its start; memccpy stops AFTER the first c;
   strsep yields an EMPTY token between adjacent delimiters where strtok skips
   them, which is what ':'-field parsers depend on. */
char *stpcpy(char *dest, const char *src);
void *memccpy(void *dest, const void *src, int c, size_t n);
void *memrchr(const void *s, int c, size_t n);
char *strsep(char **stringp, const char *delim);
char *strcasestr(const char *haystack, const char *needle);
char *strrchr(const char *s, int c);
char *strstr(const char *haystack, const char *needle);
char *strpbrk(const char *s, const char *accept);
size_t strspn(const char *s, const char *accept);
size_t strcspn(const char *s, const char *reject);
char *strtok(char *s, const char *delim);
char *strtok_r(char *s, const char *delim, char **saveptr);
int strcoll(const char *a, const char *b);
size_t strxfrm(char *dest, const char *src, size_t n);
void *memchr(const void *s, int c, size_t n);
char *strerror(int errnum);
/* XSI strerror_r: fills buf, returns 0 or ERANGE. Deliberately the XSI form,
   not GNU's char*-returning one — they disagree on the return type. */
int strerror_r(int errnum, char *buf, size_t buflen);

/* glibc's <string.h> pulls in <strings.h> under __USE_MISC, so a program that
   includes only <string.h> still gets strcasecmp/strncasecmp/bzero/ffs. Real
   code leans on that: busybox reaches strncasecmp from libbb.h, which includes
   <string.h> and never <strings.h>, and it was the single largest cause of
   "call to undeclared function" across a busybox sweep.

   Gated the way glibc gates it, and for the same reason: <strings.h> defines
   index() and ffs(), and `index` in particular is an extremely common local
   variable name. A strict-ISO translation unit must not have those names
   appear just because it asked for <string.h>. */

/* GNU extensions. Declared unconditionally rather than behind _GNU_SOURCE:
   busybox and friends reach for them without setting the macro, and crtl has
   no strict-ISO conformance mode to protect. The names below are all in the
   implementation's reserved space anyway (unlike <strings.h>'s `index`, which
   IS gated above for exactly that reason). */
void *mempcpy(void *dest, const void *src, size_t n);
char *stpncpy(char *dest, const char *src, size_t n);
char *strchrnul(const char *s, int c);
void *rawmemchr(const void *s, int c);
void *memmem(const void *hay, size_t haylen, const void *ned, size_t nedlen);
int   strverscmp(const char *a, const char *b);

/* glibc's rule, all of it: _DEFAULT_SOURCE (so __USE_MISC) is IMPLIED when
   the unit asks for no particular standard and is not strict ISO. It was only
   the explicit spellings here, so a plain `#include <string.h>` with no
   feature macro -- which on glibc sees strcasecmp -- did not; xedit's
   lisp/read.c is that. A unit that is strict (-std=c99 sets __STRICT_ANSI__)
   or names a standard (_POSIX_C_SOURCE, _XOPEN_SOURCE, _ISOC99_SOURCE ...)
   still does not get `index`. */
#if defined(_GNU_SOURCE) || defined(_DEFAULT_SOURCE) || defined(_BSD_SOURCE) || \
    defined(_SVID_SOURCE) || \
    (!defined(__STRICT_ANSI__) && !defined(_ISOC99_SOURCE) && !defined(_ISOC11_SOURCE) && \
     !defined(_ISOC2X_SOURCE) && !defined(_POSIX_SOURCE) && !defined(_POSIX_C_SOURCE) && \
     !defined(_XOPEN_SOURCE))
#include <strings.h>
#endif

char *strsignal(int sig);

/* GNU (glibc 2.32): the errno macro's NAME ("ENOENT") and strerror's text,
   both NULL for a number with no name. feature-crtl-systemd-tail-batch-2 */
const char *strerrorname_np(int errnum);
const char *strerrordesc_np(int errnum);

/* ffs for the wider types, and two curiosities of GNU */
int ffsl(long i);
int ffsll(long long i);
void *memfrob(void *s, size_t n);

#endif
