/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: string / memory helpers.
 *
 * Small, project-owned implementations used by source-backed C libraries.
 * Not a complete hosted libc.
 */

#include <stddef.h>
#include <string.h>

#if defined(__x86_64__) || defined(__aarch64__)
/* Eight bytes at a time, at any address; the byte loops below cost some
   fifteen instructions a byte, and were 60% of pixman's test suite. The string
   instructions move quadwords, not bytes: a CPU without ERMS is slow at the
   byte forms. A short block is two moves that may overlap in the middle.
   Every copy loads its last (memmove down: first) bytes before it stores
   anything, so memcpy is right for an overlap with dest below src too, which
   memmove relies on. aarch64 has no string instructions and takes a loop. */
typedef unsigned long __attribute__((__may_alias__)) pxx_u8;
typedef unsigned int __attribute__((__may_alias__)) pxx_u4;
typedef unsigned short __attribute__((__may_alias__)) pxx_u2;

void *memcpy(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    if (n >= 8) {
        unsigned long tail = *(const pxx_u8 *)(s + n - 8);
        if (n <= 16) {
            *(pxx_u8 *)d = *(const pxx_u8 *)s;
        } else {
            unsigned char *e = d + n - 8;
            size_t q = (n - 1) >> 3;
#if defined(__x86_64__)
            void *di = d;
            const void *si = s;
            __asm__ volatile ("rep movsq" : "+D" (di), "+S" (si), "+c" (q) : : "memory");
#else
            pxx_u8 *dw = (pxx_u8 *)d;
            const pxx_u8 *sw = (const pxx_u8 *)s;
            while (q > 0) {
                *dw++ = *sw++;
                q--;
            }
#endif
            *(pxx_u8 *)e = tail;
            return dest;
        }
        *(pxx_u8 *)(d + n - 8) = tail;
    } else if (n >= 4) {
        unsigned int tail = *(const pxx_u4 *)(s + n - 4);
        *(pxx_u4 *)d = *(const pxx_u4 *)s;
        *(pxx_u4 *)(d + n - 4) = tail;
    } else if (n >= 2) {
        unsigned short tail = *(const pxx_u2 *)(s + n - 2);
        *(pxx_u2 *)d = *(const pxx_u2 *)s;
        *(pxx_u2 *)(d + n - 2) = tail;
    } else if (n) {
        *d = *s;
    }
    return dest;
}

void *memmove(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    unsigned long head;
    /* dest below src, or past its end, or few enough bytes to be loaded whole */
    if ((size_t)(d - s) >= n || n <= 16)
        return memcpy(dest, src, n);
    head = *(const pxx_u8 *)s;
    while (n >= 8) {
        n -= 8;
        *(pxx_u8 *)(d + n) = *(const pxx_u8 *)(s + n);
    }
    *(pxx_u8 *)d = head;
    return dest;
}

void *memset(void *s, int c, size_t n)
{
    unsigned char *p = s;
    unsigned long v = (unsigned char)c * 0x0101010101010101UL;
    if (n >= 8) {
        *(pxx_u8 *)(p + n - 8) = v;
        if (n <= 16) {
            *(pxx_u8 *)p = v;
        } else {
            size_t q = (n - 1) >> 3;
#if defined(__x86_64__)
            void *di = p;
            __asm__ volatile ("rep stosq" : "+D" (di), "+c" (q) : "a" (v) : "memory");
#else
            pxx_u8 *w = (pxx_u8 *)p;
            while (q > 0) {
                *w++ = v;
                q--;
            }
#endif
        }
    } else if (n >= 4) {
        *(pxx_u4 *)p = (unsigned int)v;
        *(pxx_u4 *)(p + n - 4) = (unsigned int)v;
    } else {
        while (n > 0) {
            n--;
            p[n] = (unsigned char)v;
        }
    }
    return s;
}

int memcmp(const void *s1, const void *s2, size_t n)
{
    const unsigned char *a = s1;
    const unsigned char *b = s2;
    while (n >= 8 && *(const pxx_u8 *)a == *(const pxx_u8 *)b) {
        a += 8;
        b += 8;
        n -= 8;
    }
    while (n > 0) {
        if (*a != *b)
            return (int)*a - (int)*b;
        a++;
        b++;
        n--;
    }
    return 0;
}
#else
void *memcpy(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    while (n > 0) {
        *d++ = *s++;
        n--;
    }
    return dest;
}

void *memmove(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    if (d == s || n == 0)
        return dest;
    if (d < s) {
        while (n > 0) {
            *d++ = *s++;
            n--;
        }
    } else {
        d += n;
        s += n;
        while (n > 0) {
            *--d = *--s;
            n--;
        }
    }
    return dest;
}

void *memset(void *s, int c, size_t n)
{
    unsigned char *p = s;
    unsigned char v = (unsigned char)c;
    while (n > 0) {
        *p++ = v;
        n--;
    }
    return s;
}

int memcmp(const void *s1, const void *s2, size_t n)
{
    const unsigned char *a = s1;
    const unsigned char *b = s2;
    while (n > 0) {
        if (*a != *b)
            return (int)*a - (int)*b;
        a++;
        b++;
        n--;
    }
    return 0;
}

#endif

/* On the 64-bit targets the scans below go by aligned eight-byte words: such a
   read stays inside the page of a byte the caller lets us read. The 32-bit
   targets keep the byte loops, for their size.
   PXX_HAS_ZERO is nonzero exactly when one of the eight bytes is zero. */
#if defined(__x86_64__) || defined(__aarch64__)
#define PXX_WORD_SCAN 1
#define PXX_ONES 0x0101010101010101UL
#define PXX_HAS_ZERO(w) (((w) - PXX_ONES) & ~(w) & 0x8080808080808080UL)
#endif

size_t strlen(const char *s)
{
#ifdef PXX_WORD_SCAN
    const char *p = s;
    const unsigned long *q;
    while (((unsigned long)p & 7) != 0) {
        if (*p == '\0') return (size_t)(p - s);
        p++;
    }
    q = (const unsigned long *)p;
    while (PXX_HAS_ZERO(*q) == 0) q++;
    p = (const char *)q;
    while (*p != '\0') p++;
    return (size_t)(p - s);
#else
    size_t n = 0;
    while (s[n] != '\0')
        n++;
    return n;
#endif
}

/* POSIX. Reads at most `maxlen` bytes and never past them, which is the whole
   point: it is what code uses on a fixed-width field that may not be
   terminated. Returns maxlen when no NUL is found. */
size_t strnlen(const char *s, size_t maxlen)
{
#ifdef PXX_WORD_SCAN
    const char *e = memchr(s, 0, maxlen);
    return e ? (size_t)(e - s) : maxlen;
#else
    size_t n = 0;
    while (n < maxlen && s[n] != '\0')
        n++;
    return n;
#endif
}

int strcmp(const char *a, const char *b)
{
#ifdef PXX_WORD_SCAN
    if ((((unsigned long)a ^ (unsigned long)b) & 7) == 0) {
        while (((unsigned long)a & 7) != 0 && *a != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (((unsigned long)a & 7) == 0)
            while (*(const unsigned long *)a == *(const unsigned long *)b &&
                   PXX_HAS_ZERO(*(const unsigned long *)a) == 0) {
                a += 8;
                b += 8;
            }
    }
#endif
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
#ifdef PXX_WORD_SCAN
    if ((((unsigned long)a ^ (unsigned long)b) & 7) == 0) {
        while (n > 0 && ((unsigned long)a & 7) != 0 && *a != '\0' && *a == *b) {
            a++;
            b++;
            n--;
        }
        if (((unsigned long)a & 7) == 0)
            while (n >= 8 && *(const unsigned long *)a == *(const unsigned long *)b &&
                   PXX_HAS_ZERO(*(const unsigned long *)a) == 0) {
                a += 8;
                b += 8;
                n -= 8;
            }
    }
#endif
    while (n > 0 && *a != '\0' && *a == *b) {
        a++;
        b++;
        n--;
    }
    if (n == 0)
        return 0;
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

char *strcpy(char *dest, const char *src)
{
#ifdef PXX_WORD_SCAN
    return memcpy(dest, src, strlen(src) + 1);
#else
    char *d = dest;
    while ((*d++ = *src++) != '\0')
        ;
    return dest;
#endif
}

char *strncpy(char *dest, const char *src, size_t n)
{
    char *d = dest;
    while (n > 0 && *src != '\0') {
        *d++ = *src++;
        n--;
    }
    while (n > 0) {
        *d++ = '\0';
        n--;
    }
    return dest;
}

#ifdef PXX_WORD_SCAN
/* the first c in s, or its NUL */
static char *pxx_chrnul(const char *s, int c)
{
    char ch = (char)c;
    unsigned long all = (unsigned char)c * PXX_ONES, w;
    while (((unsigned long)s & 7) != 0) {
        if (*s == ch || *s == '\0')
            return (char *)s;
        s++;
    }
    for (;; s += 8) {
        w = *(const unsigned long *)s;
        if (PXX_HAS_ZERO(w) != 0)
            break;
        w ^= all;
        if (PXX_HAS_ZERO(w) != 0)
            break;
    }
    while (*s != ch && *s != '\0')
        s++;
    return (char *)s;
}
#endif

char *strchr(const char *s, int c)
{
    char ch = (char)c;
#ifdef PXX_WORD_SCAN
    s = pxx_chrnul(s, c);
    return *s == ch ? (char *)s : NULL;
#else
    while (*s != '\0') {
        if (*s == ch)
            return (char *)s;
        s++;
    }
    if (ch == '\0')
        return (char *)s;
    return NULL;
#endif
}

char *strrchr(const char *s, int c)
{
#ifdef PXX_WORD_SCAN
    return memrchr(s, c, strlen(s) + 1);
#else
    const char *last = NULL;
    char ch = (char)c;
    do {
        if (*s == ch)
            last = s;
    } while (*s++ != '\0');
    return (char *)last;
#endif
}

void *memchr(const void *s, int c, size_t n)
{
    const unsigned char *p = s;
    unsigned char ch = (unsigned char)c;
#ifdef PXX_WORD_SCAN
    unsigned long all = ch * PXX_ONES, w;
    while (n > 0 && ((unsigned long)p & 7) != 0) {
        if (*p == ch)
            return (void *)p;
        p++;
        n--;
    }
    while (n >= 8) {
        w = *(const unsigned long *)p ^ all;
        if (PXX_HAS_ZERO(w) != 0)
            break;
        p += 8;
        n -= 8;
    }
#endif
    while (n > 0) {
        if (*p == ch)
            return (void *)p;
        p++;
        n--;
    }
    return NULL;
}

char *strcat(char *dest, const char *src)
{
    strcpy(dest + strlen(dest), src);
    return dest;
}

char *strncat(char *dest, const char *src, size_t n)
{
    char *d = dest;
    while (*d != '\0')
        d++;
    while (n > 0 && *src != '\0') {
        *d++ = *src++;
        n--;
    }
    *d = '\0';
    return dest;
}

/* strlcpy / strlcat: OpenBSD's contract. The result is always NUL-terminated
   when size > 0, and the return value is strlen(src) (strlcpy) or
   min(strlen(dst), size) + strlen(src) (strlcat): the length the caller asked
   for, so a truncation is detectable as `ret >= size'. strlcat with no NUL in
   the first `size' bytes of dst writes nothing and still returns
   size + strlen(src); that is OpenBSD's and glibc's answer too. */
size_t strlcpy(char *dst, const char *src, size_t size)
{
    size_t n = strlen(src);
    if (size > 0) {
        size_t k = n < size - 1 ? n : size - 1;
        memcpy(dst, src, k);
        dst[k] = '\0';
    }
    return n;
}

size_t strlcat(char *dst, const char *src, size_t size)
{
    size_t d = 0;
    while (d < size && dst[d] != '\0')
        d++;
    if (d == size)
        return size + strlen(src);
    return d + strlcpy(dst + d, src, size - d);
}

/* explicit_bzero: every byte is written through a volatile pointer, so no
   optimiser (pxx's or a future one) may treat the wipe as a dead store just
   because the buffer is freed or goes out of scope right after. */
void explicit_bzero(void *s, size_t n)
{
    volatile unsigned char *p = (volatile unsigned char *)s;
    while (n > 0) {
        *p++ = 0;
        n--;
    }
}

/* memset_explicit (C23): the same volatile walk, any byte value */
void *memset_explicit(void *s, int c, size_t n)
{
    volatile unsigned char *p = (volatile unsigned char *)s;
    while (n > 0) {
        *p++ = (unsigned char)c;
        n--;
    }
    return s;
}

size_t strspn(const char *s, const char *accept)
{
    size_t n = 0;
    while (*s != '\0') {
        if (strchr(accept, *s) == NULL)
            break;
        s++;
        n++;
    }
    return n;
}

size_t strcspn(const char *s, const char *reject)
{
    size_t n = 0;
    while (*s != '\0') {
        if (strchr(reject, *s) != NULL)
            break;
        s++;
        n++;
    }
    return n;
}

char *strpbrk(const char *s, const char *accept)
{
    while (*s != '\0') {
        if (strchr(accept, *s) != NULL)
            return (char *)s;
        s++;
    }
    return NULL;
}

char *strstr(const char *haystack, const char *needle)
{
    size_t nlen = strlen(needle);
    if (nlen == 0)
        return (char *)haystack;
    while (*haystack != '\0') {
        if (strncmp(haystack, needle, nlen) == 0)
            return (char *)haystack;
        haystack++;
    }
    return NULL;
}

int strcoll(const char *a, const char *b)
{
    return strcmp(a, b);
}

size_t strxfrm(char *dest, const char *src, size_t n)
{
    size_t len = strlen(src);
    size_t i = 0;
    if (n > 0) {
        while (i + 1 < n && src[i] != '\0') {
            dest[i] = src[i];
            i++;
        }
        dest[i] = '\0';
    }
    return len;
}

/* strerror: the real Linux errno strings, not a stub.
 *
 * This returned the literal "error" for EVERY errnum, which made perror() and
 * strerror_r() useless and left any C program's failure reporting saying
 * nothing at all — "cannot open config: error". The strings below are gcc's
 * verbatim, and the table has since been filled to the END of the Linux errno
 * range: 0..133, EHWPOISON included. (The note here said "0..40" long after
 * that stopped being true; measured 2026-09-04, a strerror(0..134) diff
 * against gcc is byte-identical on every row.) Past 133 it falls back to
 * glibc's own "Unknown error N" wording rather than inventing one, so the diff
 * stays clean either way.
 *
 * THAT RANGE IS NOW LOAD-BEARING RATHER THAN GENEROUS. <errno.h> carried only
 * 71 of the 133 names until 2026-09-04; the other 62 were silently 0 when
 * named, so nothing could report them and nothing could test for them. With
 * the names present, ENODATA and ENOTRECOVERABLE and the rest are reachable
 * error values in real programs, and this table is what they print as.
 *
 * Returns a pointer to static storage, as the standard requires (the caller
 * must not free it), and the out-of-range branch uses a static buffer so the
 * returned pointer stays valid after return. */
static const char *const __pxx_errstr[] = {
  "Success",
  "Operation not permitted",
  "No such file or directory",
  "No such process",
  "Interrupted system call",
  "Input/output error",
  "No such device or address",
  "Argument list too long",
  "Exec format error",
  "Bad file descriptor",
  "No child processes",
  "Resource temporarily unavailable",
  "Cannot allocate memory",
  "Permission denied",
  "Bad address",
  "Block device required",
  "Device or resource busy",
  "File exists",
  "Invalid cross-device link",
  "No such device",
  "Not a directory",
  "Is a directory",
  "Invalid argument",
  "Too many open files in system",
  "Too many open files",
  "Inappropriate ioctl for device",
  "Text file busy",
  "File too large",
  "No space left on device",
  "Illegal seek",
  "Read-only file system",
  "Too many links",
  "Broken pipe",
  "Numerical argument out of domain",
  "Numerical result out of range",
  "Resource deadlock avoided",
  "File name too long",
  "No locks available",
  "Function not implemented",
  "Directory not empty",
  "Too many levels of symbolic links",
  0,   /* 41: glibc has no name here */
  "No message of desired type",
  "Identifier removed",
  "Channel number out of range",
  "Level 2 not synchronized",
  "Level 3 halted",
  "Level 3 reset",
  "Link number out of range",
  "Protocol driver not attached",
  "No CSI structure available",
  "Level 2 halted",
  "Invalid exchange",
  "Invalid request descriptor",
  "Exchange full",
  "No anode",
  "Invalid request code",
  "Invalid slot",
  0,   /* 58: glibc has no name here */
  "Bad font file format",
  "Device not a stream",
  "No data available",
  "Timer expired",
  "Out of streams resources",
  "Machine is not on the network",
  "Package not installed",
  "Object is remote",
  "Link has been severed",
  "Advertise error",
  "Srmount error",
  "Communication error on send",
  "Protocol error",
  "Multihop attempted",
  "RFS specific error",
  "Bad message",
  "Value too large for defined data type",
  "Name not unique on network",
  "File descriptor in bad state",
  "Remote address changed",
  "Can not access a needed shared library",
  "Accessing a corrupted shared library",
  ".lib section in a.out corrupted",
  "Attempting to link in too many shared libraries",
  "Cannot exec a shared library directly",
  "Invalid or incomplete multibyte or wide character",
  "Interrupted system call should be restarted",
  "Streams pipe error",
  "Too many users",
  "Socket operation on non-socket",
  "Destination address required",
  "Message too long",
  "Protocol wrong type for socket",
  "Protocol not available",
  "Protocol not supported",
  "Socket type not supported",
  "Operation not supported",
  "Protocol family not supported",
  "Address family not supported by protocol",
  "Address already in use",
  "Cannot assign requested address",
  "Network is down",
  "Network is unreachable",
  "Network dropped connection on reset",
  "Software caused connection abort",
  "Connection reset by peer",
  "No buffer space available",
  "Transport endpoint is already connected",
  "Transport endpoint is not connected",
  "Cannot send after transport endpoint shutdown",
  "Too many references: cannot splice",
  "Connection timed out",
  "Connection refused",
  "Host is down",
  "No route to host",
  "Operation already in progress",
  "Operation now in progress",
  "Stale file handle",
  "Structure needs cleaning",
  "Not a XENIX named type file",
  "No XENIX semaphores available",
  "Is a named type file",
  "Remote I/O error",
  "Disk quota exceeded",
  "No medium found",
  "Wrong medium type",
  "Operation canceled",
  "Required key not available",
  "Key has expired",
  "Key has been revoked",
  "Key was rejected by service",
  "Owner died",
  "State not recoverable",
  "Operation not possible due to RF-kill",
  "Memory page has hardware error"
};

static char __pxx_errbuf[32];

char *strerror(int errnum)
{
    int n, i, d;
    if (errnum >= 0 && errnum < (int)(sizeof(__pxx_errstr) / sizeof(__pxx_errstr[0])))
        if (__pxx_errstr[errnum])
            return (char *)__pxx_errstr[errnum];
    /* glibc's wording for anything else, built without snprintf */
    memcpy(__pxx_errbuf, "Unknown error ", 14);
    i = 14;
    n = errnum;
    if (n < 0) { __pxx_errbuf[i++] = '-'; n = -n; }
    d = 1;
    while (n / d >= 10) d *= 10;
    while (d > 0) { __pxx_errbuf[i++] = (char)('0' + (n / d) % 10); d /= 10; }
    __pxx_errbuf[i] = 0;
    return __pxx_errbuf;
}

/* strtok_r: reentrant tokenizer. Skips leading delimiters, terminates the token
   with NUL, and advances *saveptr past it. NULL `s` continues from *saveptr.
   Built on strspn/strcspn (delimiter-set skip/scan). */
char *strtok_r(char *s, const char *delim, char **saveptr) {
  char *tok;
  if (s == 0) s = *saveptr;
  s += strspn(s, delim);          /* skip leading delimiters */
  if (*s == 0) { *saveptr = s; return 0; }
  tok = s;
  s += strcspn(s, delim);         /* scan to next delimiter (or end) */
  if (*s != 0) { *s = 0; s++; }   /* terminate token, step past delimiter */
  *saveptr = s;
  return tok;
}

/* strtok: classic non-reentrant tokenizer over a static save-pointer. */
static char *__pxx_strtok_save;
char *strtok(char *s, const char *delim) {
  return strtok_r(s, delim, &__pxx_strtok_save);
}

/* ---- the assumed-libc batch (feature-crtl-libc-gap-batch-2026-08) ----------
 * Found by a differential probe against gcc rather than by waiting for a
 * corpus to trip them: real C reaches for all of these routinely.
 */

/* stpcpy: like strcpy but returns a pointer to the destination's NUL rather
 * than to its start — the whole reason to use it, since it lets a caller chain
 * appends without re-walking what it just wrote. */
char *stpcpy(char *dest, const char *src) {
#ifdef PXX_WORD_SCAN
  size_t n = strlen(src);
  memcpy(dest, src, n + 1);
  return dest + n;
#else
  while ((*dest = *src) != 0) { dest++; src++; }
  return dest;                    /* the NUL, not the start */
#endif
}

/* memccpy: copy at most n bytes, stopping AFTER the first occurrence of c.
 * Returns the byte past that copy of c, or NULL if c never appeared. */
void *memccpy(void *dest, const void *src, int c, size_t n) {
  unsigned char *d = (unsigned char *)dest;
  const unsigned char *s = (const unsigned char *)src;
  unsigned char t = (unsigned char)c;
  size_t i;
  for (i = 0; i < n; i++) {
    d[i] = s[i];
    if (s[i] == t) return &d[i + 1];
  }
  return 0;
}

/* memrchr: last occurrence of c in the first n bytes. Walks backwards, so an
 * n of 0 must not index at all. */
void *memrchr(const void *s, int c, size_t n) {
  const unsigned char *p = (const unsigned char *)s;
  unsigned char t = (unsigned char)c;
#ifdef PXX_WORD_SCAN
  unsigned long all = t * PXX_ONES, w;
  while (n > 0 && ((unsigned long)(p + n) & 7) != 0) {
    n--;
    if (p[n] == t) return (void *)&p[n];
  }
  while (n >= 8) {
    w = *(const unsigned long *)(p + n - 8) ^ all;
    if (PXX_HAS_ZERO(w) != 0) break;
    n -= 8;
  }
#endif
  while (n > 0) {
    n--;
    if (p[n] == t) return (void *)&p[n];
  }
  return 0;
}

/* strsep: the reentrant strtok replacement, and NOT equivalent to it — strsep
 * returns an EMPTY token for two adjacent delimiters where strtok skips them,
 * which is the behaviour parsers of ':'-separated fields depend on. Advances
 * *stringp past the delimiter, or sets it to NULL at the end. */
char *strsep(char **stringp, const char *delim) {
  char *s = *stringp;
  char *p;
  if (!s) return 0;
  p = s + strcspn(s, delim);
  if (*p) { *p = 0; *stringp = p + 1; }
  else *stringp = 0;
  return s;
}

/* strcasestr: strstr ignoring ASCII case. Not locale-aware, matching what the
 * GNU version does for the ASCII range that callers actually use. */
static int __pxx_lc(int ch) {
  if (ch >= 'A' && ch <= 'Z') return ch + 32;
  return ch;
}
char *strcasestr(const char *haystack, const char *needle) {
  size_t i, j;
  if (!*needle) return (char *)haystack;
  for (i = 0; haystack[i]; i++) {
    for (j = 0; needle[j]; j++)
      if (__pxx_lc((unsigned char)haystack[i + j]) != __pxx_lc((unsigned char)needle[j]))
        break;
    if (!needle[j]) return (char *)&haystack[i];
  }
  return 0;
}

/* strerror_r: the XSI form — writes into the caller's buffer and returns 0, or
 * ERANGE when it does not fit. NOT the GNU form (which returns char* and may
 * ignore the buffer); the two disagree on the return type, and code that tests
 * the result as an int is the common case. Always NUL-terminates on success. */
int strerror_r(int errnum, char *buf, size_t buflen) {
  const char *e = strerror(errnum);
  size_t n = strlen(e);
  if (!buf || buflen == 0) return 34;      /* ERANGE */
  if (n + 1 > buflen) return 34;
  memcpy(buf, e, n + 1);
  return 0;
}

/* ---- GNU extensions ------------------------------------------------------- */

/* mempcpy returns the END of the copy (dest + n), which is what makes it worth
   having: chained appends need no running offset. Same copy semantics as
   memcpy — the regions must not overlap. */
void *mempcpy(void *dest, const void *src, size_t n) {
  memcpy(dest, src, n);
  return (char *)dest + n;
}

/* stpncpy: strncpy's return value, fixed. strncpy returns dest (useless);
   stpncpy returns a pointer to the NUL it wrote, or to dest+n when the source
   did not fit. Like strncpy it PADS the remainder with NULs. */
char *stpncpy(char *dest, const char *src, size_t n) {
  size_t i = 0;
  while (i < n && src[i]) { dest[i] = src[i]; i++; }
  { size_t j = i; while (j < n) dest[j++] = 0; }
  return dest + i;
}

/* strchrnul: strchr that returns the terminating NUL instead of NULL when the
   character is absent, so the result is always dereferenceable and the caller
   needs no branch. Searching for '\0' finds the terminator, as in strchr. */
char *strchrnul(const char *s, int c) {
#ifdef PXX_WORD_SCAN
  return pxx_chrnul(s, c);
#else
  char ch = (char)c;
  while (*s && *s != ch) s++;
  return (char *)s;
#endif
}

/* rawmemchr: memchr with no bound, for when the byte is KNOWN to be present.
   Undefined if it is not — that is the contract, and the speed is the point. */
void *rawmemchr(const void *s, int c) {
  const unsigned char *p = (const unsigned char *)s;
  unsigned char ch = (unsigned char)c;
#ifdef PXX_WORD_SCAN
  unsigned long all = ch * PXX_ONES, w;
  while (((unsigned long)p & 7) != 0) {
    if (*p == ch) return (void *)p;
    p++;
  }
  for (;; p += 8) {
    w = *(const unsigned long *)p ^ all;
    if (PXX_HAS_ZERO(w) != 0) break;
  }
#endif
  while (*p != ch) p++;
  return (void *)p;
}

/* memmem: the substring search, for bytes rather than strings. An empty needle
   matches at the start, as in glibc. Naive O(n*m); correctness first. */
void *memmem(const void *hay, size_t haylen, const void *ned, size_t nedlen) {
  const unsigned char *h = (const unsigned char *)hay;
  const unsigned char *n = (const unsigned char *)ned;
  size_t i, j;
  if (nedlen == 0) return (void *)h;
  if (nedlen > haylen) return 0;
  for (i = 0; i + nedlen <= haylen; i++) {
    for (j = 0; j < nedlen; j++) if (h[i + j] != n[j]) break;
    if (j == nedlen) return (void *)(h + i);
  }
  return 0;
}

/* strverscmp: strcmp, except that a run of digits compares as a NUMBER, so
   "file9" sorts before "file10". glibc's rule, which is subtler than "compare
   the integers": a digit run with LEADING ZEROS is a fractional part and sorts
   BEFORE one without, so "file.01" < "file.1". We reproduce that, because the
   callers that reach for this function are the ones that care about it. */
static int pxx_isdig(unsigned char c) { return c >= '0' && c <= '9'; }

int strverscmp(const char *a, const char *b) {
  const unsigned char *p = (const unsigned char *)a;
  const unsigned char *q = (const unsigned char *)b;

  while (*p && *p == *q) { p++; q++; }

  /* Back up over any digit run we walked INTO, so the comparison sees whole
     numbers: "file10" vs "file9" diverges at '1' vs '9', mid-number. */
  if (pxx_isdig(*p) || pxx_isdig(*q)) {
    const unsigned char *sp = p, *sq = q;
    while (sp > (const unsigned char *)a && pxx_isdig(sp[-1])) { sp--; sq--; }
    if (pxx_isdig(*sp) && pxx_isdig(*sq)) {
      int za = (*sp == '0'), zb = (*sq == '0');
      if (za || zb) {
        /* fractional: leading zeros sort first, then plain lexicographic */
        if (za != zb) return za ? -1 : 1;
        return (int)*p - (int)*q;
      }
      { const unsigned char *ea = sp, *eb = sq;
        while (pxx_isdig(*ea)) ea++;
        while (pxx_isdig(*eb)) eb++;
        if (ea - sp != eb - sq) return (ea - sp) < (eb - sq) ? -1 : 1; }
      return (int)*p - (int)*q;
    }
  }
  return (int)*p - (int)*q;
}

/* strsignal: the human name of a signal.
 *
 * The strings are glibc's VERBATIM, read off the host rather than invented,
 * because they are OUTPUT: a shell prints them for a killed child ("Segmentation
 * fault", "Killed") and any differential test against a gcc-built binary
 * compares them byte for byte. A plausible synonym would be a silent diff on
 * every job that dies.
 *
 * Declared in <string.h>, which is where POSIX puts it, not in <signal.h> --
 * and DEFINED here for the same reason. It was in signal.c, where it reads
 * more naturally, and that made it unreachable: including only <string.h>
 * auto-pulls crtl/src/string.c and nothing else, so the symbol resolved from
 * the system libc instead. Caught by tools/crtl_reachability.py. The table is
 * indexed by signal number and names no SIG* constant, so living here costs
 * this file no new include.
 *
 * The returned pointer is to storage the caller must not modify and that a
 * later call may overwrite -- the same contract glibc has. Only the unknown
 * branch actually uses the buffer; the named signals return string literals. */
static char __strsignal_buf[32];

char *strsignal(int sig) {
  static const char *const names[] = {
    /*  0 */ 0,
    /*  1 */ "Hangup",
    /*  2 */ "Interrupt",
    /*  3 */ "Quit",
    /*  4 */ "Illegal instruction",
    /*  5 */ "Trace/breakpoint trap",
    /*  6 */ "Aborted",
    /*  7 */ "Bus error",
    /*  8 */ "Floating point exception",
    /*  9 */ "Killed",
    /* 10 */ "User defined signal 1",
    /* 11 */ "Segmentation fault",
    /* 12 */ "User defined signal 2",
    /* 13 */ "Broken pipe",
    /* 14 */ "Alarm clock",
    /* 15 */ "Terminated",
    /* 16 */ "Stack fault",
    /* 17 */ "Child exited",
    /* 18 */ "Continued",
    /* 19 */ "Stopped (signal)",
    /* 20 */ "Stopped",
    /* 21 */ "Stopped (tty input)",
    /* 22 */ "Stopped (tty output)",
    /* 23 */ "Urgent I/O condition",
    /* 24 */ "CPU time limit exceeded",
    /* 25 */ "File size limit exceeded",
    /* 26 */ "Virtual timer expired",
    /* 27 */ "Profiling timer expired",
    /* 28 */ "Window changed",
    /* 29 */ "I/O possible",
    /* 30 */ "Power failure",
    /* 31 */ "Bad system call"
  };
  if (sig > 0 && sig < (int)(sizeof(names) / sizeof(names[0])) && names[sig])
    return (char *)names[sig];
  /* glibc's exact wording for anything else, signal 0 included. */
  {
    char *p = __strsignal_buf;
    const char *pre = "Unknown signal ";
    int n = sig, neg = 0, i = 0;
    char digits[16];
    while (*pre) *p++ = *pre++;
    if (n < 0) { neg = 1; n = -n; }
    if (n == 0) digits[i++] = '0';
    while (n > 0) { digits[i++] = (char)('0' + n % 10); n /= 10; }
    if (neg) *p++ = '-';
    while (i > 0) *p++ = digits[--i];
    *p = '\0';
  }
  return __strsignal_buf;
}

/* strerrorname_np: the names crtl's <errno.h> defines, one per number (the
   first spelling where two share one, as glibc answers: EAGAIN, EDEADLK,
   EOPNOTSUPP). Generated from <errno.h>. */
static const char *const __pxx_errname[134] = {
  [1] = "EPERM",
  [2] = "ENOENT",
  [3] = "ESRCH",
  [4] = "EINTR",
  [5] = "EIO",
  [6] = "ENXIO",
  [7] = "E2BIG",
  [8] = "ENOEXEC",
  [9] = "EBADF",
  [10] = "ECHILD",
  [11] = "EAGAIN",
  [12] = "ENOMEM",
  [13] = "EACCES",
  [14] = "EFAULT",
  [15] = "ENOTBLK",
  [16] = "EBUSY",
  [17] = "EEXIST",
  [18] = "EXDEV",
  [19] = "ENODEV",
  [20] = "ENOTDIR",
  [21] = "EISDIR",
  [22] = "EINVAL",
  [23] = "ENFILE",
  [24] = "EMFILE",
  [25] = "ENOTTY",
  [26] = "ETXTBSY",
  [27] = "EFBIG",
  [28] = "ENOSPC",
  [29] = "ESPIPE",
  [30] = "EROFS",
  [31] = "EMLINK",
  [32] = "EPIPE",
  [33] = "EDOM",
  [34] = "ERANGE",
  [35] = "EDEADLK",
  [36] = "ENAMETOOLONG",
  [37] = "ENOLCK",
  [38] = "ENOSYS",
  [39] = "ENOTEMPTY",
  [40] = "ELOOP",
  [42] = "ENOMSG",
  [43] = "EIDRM",
  [44] = "ECHRNG",
  [45] = "EL2NSYNC",
  [46] = "EL3HLT",
  [47] = "EL3RST",
  [48] = "ELNRNG",
  [49] = "EUNATCH",
  [50] = "ENOCSI",
  [51] = "EL2HLT",
  [52] = "EBADE",
  [53] = "EBADR",
  [54] = "EXFULL",
  [55] = "ENOANO",
  [56] = "EBADRQC",
  [57] = "EBADSLT",
  [59] = "EBFONT",
  [60] = "ENOSTR",
  [61] = "ENODATA",
  [62] = "ETIME",
  [63] = "ENOSR",
  [64] = "ENONET",
  [65] = "ENOPKG",
  [66] = "EREMOTE",
  [67] = "ENOLINK",
  [68] = "EADV",
  [69] = "ESRMNT",
  [70] = "ECOMM",
  [71] = "EPROTO",
  [72] = "EMULTIHOP",
  [73] = "EDOTDOT",
  [74] = "EBADMSG",
  [75] = "EOVERFLOW",
  [76] = "ENOTUNIQ",
  [77] = "EBADFD",
  [78] = "EREMCHG",
  [79] = "ELIBACC",
  [80] = "ELIBBAD",
  [81] = "ELIBSCN",
  [82] = "ELIBMAX",
  [83] = "ELIBEXEC",
  [84] = "EILSEQ",
  [85] = "ERESTART",
  [86] = "ESTRPIPE",
  [87] = "EUSERS",
  [88] = "ENOTSOCK",
  [89] = "EDESTADDRREQ",
  [90] = "EMSGSIZE",
  [91] = "EPROTOTYPE",
  [92] = "ENOPROTOOPT",
  [93] = "EPROTONOSUPPORT",
  [94] = "ESOCKTNOSUPPORT",
  [95] = "EOPNOTSUPP",
  [96] = "EPFNOSUPPORT",
  [97] = "EAFNOSUPPORT",
  [98] = "EADDRINUSE",
  [99] = "EADDRNOTAVAIL",
  [100] = "ENETDOWN",
  [101] = "ENETUNREACH",
  [102] = "ENETRESET",
  [103] = "ECONNABORTED",
  [104] = "ECONNRESET",
  [105] = "ENOBUFS",
  [106] = "EISCONN",
  [107] = "ENOTCONN",
  [108] = "ESHUTDOWN",
  [109] = "ETOOMANYREFS",
  [110] = "ETIMEDOUT",
  [111] = "ECONNREFUSED",
  [112] = "EHOSTDOWN",
  [113] = "EHOSTUNREACH",
  [114] = "EALREADY",
  [115] = "EINPROGRESS",
  [116] = "ESTALE",
  [117] = "EUCLEAN",
  [118] = "ENOTNAM",
  [119] = "ENAVAIL",
  [120] = "EISNAM",
  [121] = "EREMOTEIO",
  [122] = "EDQUOT",
  [123] = "ENOMEDIUM",
  [124] = "EMEDIUMTYPE",
  [125] = "ECANCELED",
  [126] = "ENOKEY",
  [127] = "EKEYEXPIRED",
  [128] = "EKEYREVOKED",
  [129] = "EKEYREJECTED",
  [130] = "EOWNERDEAD",
  [131] = "ENOTRECOVERABLE",
  [132] = "ERFKILL",
  [133] = "EHWPOISON"
};

const char *strerrorname_np(int errnum)
{
    if (errnum < 0 || errnum >= (int)(sizeof(__pxx_errname) / sizeof(__pxx_errname[0])))
        return NULL;
    return __pxx_errname[errnum];
}

const char *strerrordesc_np(int errnum)
{
    if (errnum >= 0 && errnum < (int)(sizeof(__pxx_errstr) / sizeof(__pxx_errstr[0])) && __pxx_errstr[errnum])
        return __pxx_errstr[errnum];
    return NULL;
}

int ffsll(long long i)
{
  unsigned long long u = (unsigned long long)i;
  int n = 1;
  if (u == 0) return 0;
  while ((u & 1) == 0) { u >>= 1; n++; }
  return n;
}

int ffsl(long i) { return ffsll((long long)i); }

void *memfrob(void *s, size_t n)
{
  unsigned char *p = (unsigned char *)s;
  while (n-- > 0) *p++ ^= 42;
  return s;
}
