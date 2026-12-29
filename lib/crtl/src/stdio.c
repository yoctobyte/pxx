/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: stdio — printf family + the buffered-stream veneer.
 *
 * Project-owned, libc-free. The number/format engine (__crtl_vformat) is pure
 * computation and depends on nothing but the va_list it is handed, so the
 * buffer-only entry points (vsnprintf/snprintf/sprintf/vsprintf) need no
 * syscall at all. The stream entry points (printf/fprintf/fwrite/fputs/...)
 * funnel every byte through ONE sink, __pxx_write, which is the libc-free
 * fd-write primitive the platform (PAL / Pascal RTL) provides — see
 * track-a-c-stdio-needs-pascal-import-and-data-relocs.
 *
 * STATUS (2026-06-26, master): RUNS libc-free on the current compiler. The byte
 * sink (__pxx_write/__pxx_read) resolves to the Pascal PAL via lib/rtl/pxxcio.pas;
 * stdout/stderr/stdin are real FILE objects. printf/snprintf %d/%i/%u/%x/%o/%p/
 * %c/%s/%f/%e/%g + flags/width/precision all match gcc stdout. The gating
 * blockers (va_arg-nonint, double-vararg, data-reloc, ternary-string-literal,
 * float-cast/arith) are all closed. %f/%e/%g digits come from an EXACT
 * no-libm binary->decimal engine (__crtl_dexp_*): correctly rounded at any
 * precision, honoring the C99 rounding mode (fesetround) at the cut.
 */

#include <stdarg.h>
#include <stddef.h>
#include <errno.h>
#include <unistd.h>   /* read/write/close/lseek/pread/pwrite live there now */
#include <sys/wait.h>
/* vsscanf below delegates numeric conversions to strtol/strtod and skips
   whitespace with isspace. Include the crtl headers (not bare externs) so the
   auto-pull links their libc-free bodies (stdlib.c / ctype.c) — otherwise they
   stay unresolved and only "work" on targets that can DT_NEEDED libc, breaking
   the static riscv32/xtensa image. */
#include <stdlib.h>
#include <ctype.h>
#include <string.h>   /* strerror, for %m */
#include <fenv.h>     /* __pxx_fegetround, for the rounding decision at the cut.
                         A bare `extern` sat at its use below until 2026-09-19;
                         the include is what auto-pulls src/fenv.c, which is
                         where wasm32's definition lives -- that target has no
                         machine code for EmitCFenvStubs to write, so the symbol
                         was otherwise an unresolved import in every hosted
                         module. Preprocesses to nothing everywhere else. */

#ifndef EOF
#define EOF (-1)
#endif
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SEEK_CUR
#define SEEK_CUR 1
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif

/* libc-free byte sink: write `n` bytes of `buf` to fd. Provided by the platform
   (posix syscall / ESP-IDF) the same way Pascal's RTL IO is. */
extern long __pxx_write(int fd, const void *buf, unsigned long n);
extern void *__pxx_malloc(long n);
extern void __pxx_free(void *p);
extern long __pxx_read(int fd, void *buf, unsigned long n);
/* fd 0 is shared with Pascal's readers (lib/rtl/pxxcio.pas): take the byte
   they hold before reading the fd, and hand an ungetc to them. */
extern int __pxx_stdin_take(void);
extern int __pxx_stdin_unget(int c);
extern int __pxx_open(const char *path, int flags, int mode);
extern int __pxx_close(int fd);
/* offset/return are 64-bit to match the Pascal bridge (__pxx_seek's `offset:
   Int64`) — passing a native 32-bit `long` left the high word garbage on
   riscv32 (i386/arm32 only survived because SEEK_SET's 0 whence happened to zero
   it), so seeks failed with EFAULT. File offsets are 64-bit anyway. */
extern long long __pxx_seek(int fd, long long offset, int whence);
extern int __pxx_remove(const char *path);
extern int __pxx_rename(const char *oldPath, const char *newPath);

/* The definition behind the declaration in <errno.h>. THE TWO SPELLINGS MUST
   AGREE, including the guard: if the header says per-thread here and this says
   shared, the tentative definition silently becomes a second, NON-thread-local
   object and the race comes back with nothing to show for it.
   Guarded on the same macro as the header, which is the point: one condition,
   defined in one place (cpreproc.inc), so the declaration and the definition
   cannot disagree about which arm they are on. */
#ifdef __pxx_thread_local__
__thread int errno;
#else
int errno;
#endif

/* ---- FILE + the standard streams ------------------------------------------ */

#define PXX_UNGET_MAX 8

struct _IO_FILE {   /* glibc's and musl's tag; see include/stdio.h */
  int fd;
  int err;
  int eof;
  int heap;
  /* PUSHBACK STACK, not a single character. C guarantees only one level of
     ungetc and one level is all lua's chunk loader ever used -- but vfscanf
     below needs to look several characters ahead to decide whether a numeric
     field has ended (`0x' with no digit behind it, a lone `-', an exponent
     that never arrived) and then put back everything the conversion did not
     consume. A deeper stack is a strict superset of the guarantee, so nothing
     that worked against one level can notice. Pushing onto a full stack fails,
     which is what ungetc's -1 return is for. */
  unsigned char ungetbuf[PXX_UNGET_MAX];
  int ungetn;  /* how many are pending; they come back LAST-pushed-first */
  /* READ BUFFER, for streams from fopen/fdopen/popen only (rbuffered = 1).
     Unbuffered, an fgetc loop was one read() per byte: 18 s for 10 MB where
     glibc takes 0.09 s. stdin stays unbuffered on purpose: a mixed program's
     Pascal ReadLn reads fd 0 itself, and bytes parked here would be lost to it.
     Writes to fd 0-2 stay unbuffered (feature-c-crtl-stdio-buffering-and-setvbuf:
     the ordering against Pascal writeln); other fds have the write buffer
     below. Before any write, seek or flush, unread
     bytes are given back to the fd (__crtl_rdrop), so the descriptor's
     position is the stream's logical one again. Static initialisers above
     list fewer fields: these default to zero, i.e. unbuffered. */
  int rbuffered;
  unsigned char *rbuf;  /* PXX_RBUF_SIZE bytes, allocated on first read */
  int rpos, rlen;       /* next unread byte; bytes valid in rbuf */
  /* MEMORY STREAM (open_memstream): no fd; output goes into mbuf at mpos,
     the stream position, which fseek/rewind move as glibc's do. The caller
     reads the buffer's address and the size through *mbufp and *msizep: the
     size is the POSITION (POSIX: the smaller of the length and the position),
     set after every write and by fflush and fclose. mcap is the allocation,
     always > mpos; every byte past what was written is zero, so the contents
     end in a NUL wherever writing stopped, and a seek past the end reads back
     zeros. */
  int mem;
  char **mbufp;
  size_t *msizep;
  size_t mcap;
  char *mbuf;
  size_t mpos;
  /* FIXED MEMORY STREAM (fmemopen): no fd. The caller's buffer IS the read
     buffer -- rbuf, with rpos the stream position and rlen the end of the
     contents -- so every read path above works on it unchanged; mcap is the
     buffer's size, writes go in at rpos and never past mcap. fown: the
     buffer was allocated here (a NULL buf) and fclose frees it. */
  int fmem;
  int fown;
  int lockby; /* __fsetlocking's last answer: 0 internal, 1 by the caller */
  /* WRITE BUFFER, for a stream fopen/fdopen/popen made on a descriptor above
     2 (wbuffered = 1). Such a stream cannot interleave with Pascal's writeln,
     which writes fd 1 and 2 itself, so buffering it reorders nothing -- the
     ordering against writeln is why stdout and stderr stay unbuffered.
     Unbuffered, each fwrite was its own write(2): 30,002 for a 200x150 PPM
     written three bytes at a time, where glibc makes 3. Flushed by fflush,
     fclose, a seek, a read on the same stream, setvbuf(_IONBF) and exit;
     ftell counts what is pending. feature-c-crtl-stdio-buffering-and-setvbuf */
  int wbuffered;         /* 0 writes through, 1 full (_IOFBF), 2 line (_IOLBF) */
  unsigned char *wbuf;  /* PXX_WBUF_SIZE bytes, allocated on first write */
  int wlen;             /* bytes pending in wbuf */
};
typedef struct _IO_FILE FILE;

#define PXX_RBUF_SIZE 4096
#define PXX_WBUF_SIZE 4096

static FILE __crtl_stdin  = { 0, 0, 0, 0, { 0 }, 0 };
static FILE __crtl_stdout = { 1, 0, 0, 0, { 0 }, 0 };
static FILE __crtl_stderr = { 2, 0, 0, 0, { 0 }, 0 };
static FILE __crtl_files[16];

FILE *stdin  = &__crtl_stdin;
FILE *stdout = &__crtl_stdout;
FILE *stderr = &__crtl_stderr;

/* Give unread buffered bytes back: seek the fd back over them (a pipe cannot
   seek; there they are simply dropped, as glibc does) and empty the buffer. */
static void __crtl_rdrop(FILE *s) {
  if (s->fmem) return;   /* the buffer is the stream; nothing to give back */
  if (s->rlen > s->rpos)
    __pxx_seek(s->fd, -(long long)(s->rlen - s->rpos), SEEK_CUR);
  s->rpos = 0;
  s->rlen = 0;
}

/* Refill the read buffer: > 0 bytes now available, 0 end of file, < 0 error.
   No buffer memory: read nothing here and let the caller go unbuffered. */
static long __crtl_rfill(FILE *s) {
  long r;
  if (s->fmem) { s->eof = 1; return 0; }   /* past the contents: end of file */
  if (!s->rbuf) {
    s->rbuf = (unsigned char *)__pxx_malloc(PXX_RBUF_SIZE);
    if (!s->rbuf) { s->rbuffered = 0; return -2; }
  }
  s->rpos = 0;
  s->rlen = 0;
  if (s->wlen && __crtl_wflush(s) < 0) return -1;   /* a read follows the writes */
  r = __pxx_read(s->fd, s->rbuf, PXX_RBUF_SIZE);
  if (r < 0) { s->err = 1; return -1; }
  if (r == 0) { s->eof = 1; return 0; }
  s->rlen = (int)r;
  return r;
}

static FILE *__crtl_alloc_file(void) {
  int i;
  for (i = 0; i < 16; i++) {
    if (!__crtl_files[i].heap) {
      __crtl_files[i].heap = 1;
      return &__crtl_files[i];
    }
  }
  return 0;
}

/* a memory stream's buffer grown to at least NEED bytes, the new part zeroed */
static int __crtl_mgrow(FILE *f, size_t need) {
  size_t cap = f->mcap ? f->mcap : 64;
  char *nb;
  if (need <= f->mcap) return 0;
  while (cap < need) cap *= 2;
  nb = (char *)__pxx_malloc((long)cap);
  if (!nb) { f->err = 1; errno = ENOMEM; return -1; }
  if (f->mbuf) { memcpy(nb, f->mbuf, f->mcap); __pxx_free(f->mbuf); }
  memset(nb + f->mcap, 0, cap - f->mcap);
  f->mbuf = nb;
  f->mcap = cap;
  *f->mbufp = nb;
  return 0;
}

/* open_memstream (POSIX 2008): a write-only stream into a growing buffer.
   *bufp and *sizep hold the text written so far (NUL-terminated, the NUL
   not counted); after fclose the caller frees *bufp. libdrm builds its
   format-modifier names with it (xf86drm.c). */
FILE *open_memstream(char **bufp, size_t *sizep) {
  FILE *f;
  if (!bufp || !sizep) { errno = EINVAL; return 0; }
  f = __crtl_alloc_file();
  if (!f) { errno = EMFILE; return 0; }
  f->fd = -1; f->err = 0; f->eof = 0; f->ungetn = 0;
  f->rbuffered = 0; f->rpos = 0; f->rlen = 0;
  f->mem = 1; f->mbufp = bufp; f->msizep = sizep; f->mcap = 0;
  f->mbuf = 0; f->mpos = 0;
  /* an empty stream still reads back as "" */
  if (__crtl_mgrow(f, 1) < 0) { f->mem = 0; f->heap = 0; return 0; }
  *bufp = f->mbuf; *sizep = 0;
  return f;
}

/* fmemopen (POSIX 2008): a stream over SIZE bytes of the caller's memory
   (or of memory allocated here when buf is NULL, freed by fclose). glibc's
   rules, which are the reference: "r" reads all SIZE bytes; "w" writes from
   the start and leaves the buffer as it is until written (only "w+" empties
   it); "a" starts at the first NUL. A `b' changes nothing. A write that does
   not end in a NUL keeps room for one and puts it after the contents; a
   write stops at SIZE and fails with ENOSPC when nothing fits.
   libsmartcols parses a filter expression with a flex scanner reading one
   (util-linux libsmartcols/src/filter.c). */
FILE *fmemopen(void *buf, size_t size, const char *mode) {
  FILE *f;
  size_t i;
  if (!mode || (mode[0] != 'r' && mode[0] != 'w' && mode[0] != 'a')) {
    errno = EINVAL; return 0;
  }
  f = __crtl_alloc_file();
  if (!f) { errno = EMFILE; return 0; }
  f->fown = 0;
  if (!buf) {
    buf = __pxx_malloc((long)(size ? size : 1));
    if (!buf) { f->heap = 0; errno = ENOMEM; return 0; }
    ((char *)buf)[0] = 0;
    f->fown = 1;
  } else if (mode[0] == 'w' && mode[1] == '+' && size > 0) {
    ((char *)buf)[0] = 0;
  }
  f->fd = -1; f->err = 0; f->eof = 0; f->ungetn = 0;
  f->mem = 0; f->mbufp = 0; f->msizep = 0;
  f->fmem = 1; f->mcap = size;
  f->rbuffered = 1;
  f->rbuf = (unsigned char *)buf;
  f->rpos = 0;
  f->rlen = 0;
  if (mode[0] == 'r') f->rlen = (int)size;
  else if (mode[0] == 'a') {             /* from the first NUL */
    for (i = 0; i < size && ((char *)buf)[i]; i++) ;
    f->rlen = (int)i;
    f->rpos = (int)i;
  }
  return f;
}

/* ---- format engine -------------------------------------------------------- */

/* Unsigned -> string, MSB-first, into `out`; returns digit count. */
/* Takes unsigned long long, not unsigned long: on ILP32 a `long` is 32-bit, so a
   %llx / %llu value would be truncated on the way in (bug-crtl-printf-ll-ilp32). */
static int __crtl_utoa(char *out, unsigned long long v, int base, int upper) {
  char tmp[32];
  int n = 0, i, r;
  char d;
  if (v == 0) {
    tmp[n++] = '0';
  } else {
    while (v) {
      r = (int)(v % (unsigned long)base);
      if (r < 10) d = (char)('0' + r);
      else if (upper) d = (char)('A' + r - 10);
      else d = (char)('a' + r - 10);
      tmp[n++] = d;
      v = v / (unsigned long)base;
    }
  }
  for (i = 0; i < n; i++) out[i] = tmp[n - 1 - i];
  return n;
}

/* ---- EXACT binary->decimal expansion of a finite double -----------------
   Every finite double is m * 2^e2 with m < 2^53, so its decimal expansion is
   finite: <= 309 integer digits and <= 1074 fraction digits. Computed with
   schoolbook decimal doubling/halving on the mantissa — no floating rounding
   anywhere, so printf digits are exact at ANY precision. This replaced the
   scaled-multiply extraction, whose product left the double's exact-integer
   range at >= 16 significant digits and printed sqrt(2)'s 16th digit as ...52
   instead of ...51 (quickjs js_dtoa round-trip search — every Math.* result
   showed a 1-ulp tail). Cost: worst case ~1.5M digit ops (subnormals);
   typical values are a few dozen halvings. */
#define CRTL_DDI 340
#define CRTL_DDF 1120
struct __crtl_dexp {
  char di[CRTL_DDI]; int ni;   /* integer part, MSB first (ni >= 1) */
  char df[CRTL_DDF]; int nf;   /* fraction part, first digit after the point */
};
static void __crtl_dexp_double(struct __crtl_dexp *x) {
  int i, c = 0, t;
  for (i = x->nf - 1; i >= 0; i--) {
    t = x->df[i] * 2 + c; x->df[i] = (char)(t % 10); c = t / 10;
  }
  while (x->nf > 0 && x->df[x->nf - 1] == 0) x->nf--;   /* strip trailing 0s */
  for (i = x->ni - 1; i >= 0; i--) {
    t = x->di[i] * 2 + c; x->di[i] = (char)(t % 10); c = t / 10;
  }
  if (c && x->ni < CRTL_DDI) {
    for (i = x->ni; i > 0; i--) x->di[i] = x->di[i - 1];
    x->di[0] = (char)c; x->ni++;
  }
}
static void __crtl_dexp_halve(struct __crtl_dexp *x) {
  int i, rem = 0, t;
  for (i = 0; i < x->ni; i++) {
    t = rem * 10 + x->di[i]; x->di[i] = (char)(t / 2); rem = t % 2;
  }
  while (x->ni > 1 && x->di[0] == 0) {                  /* strip leading 0s */
    for (i = 1; i < x->ni; i++) x->di[i - 1] = x->di[i];
    x->ni--;
  }
  for (i = 0; i < x->nf; i++) {
    t = rem * 10 + x->df[i]; x->df[i] = (char)(t / 2); rem = t % 2;
  }
  if (rem && x->nf < CRTL_DDF) x->df[x->nf++] = 5;
}
static void __crtl_dexp_init(struct __crtl_dexp *x, double a) {
  unsigned long long b, m; int be, e2, i;
  char tmp[20]; int nt = 0;
  b = *(unsigned long long *)&a;
  be = (int)((b >> 52) & 0x7FF);
  m  = b & 0xFFFFFFFFFFFFFULL;
  if (be > 0) { m |= 1ULL << 52; e2 = be - 1075; }
  else e2 = -1074;                                       /* subnormal */
  if (m == 0) { x->ni = 1; x->di[0] = 0; x->nf = 0; return; }
  nt = 0;
  while (m > 0) { tmp[nt++] = (char)(m % 10ULL); m = m / 10ULL; }
  x->ni = nt;
  for (i = 0; i < nt; i++) x->di[i] = tmp[nt - 1 - i];
  x->nf = 0;
  while (e2 > 0) { __crtl_dexp_double(x); e2--; }
  while (e2 < 0) { __crtl_dexp_halve(x); e2++; }
}
/* digit at position p, where p = 0 is the last integer digit (units), p > 0
   counts left of it, p < 0 counts fraction digits right of the point */
static int __crtl_dexp_at(const struct __crtl_dexp *x, int p) {
  if (p >= 0) { if (p >= x->ni) return 0; return x->di[x->ni - 1 - p]; }
  p = -p - 1;
  if (p >= x->nf) return 0;
  return x->df[p];
}
/* true if any nonzero digit exists strictly below position p */
static int __crtl_dexp_rest(const struct __crtl_dexp *x, int p) {
  int i;
  for (i = p - 1; i >= -x->nf; i--)
    if (__crtl_dexp_at(x, i) != 0) return 1;
  return 0;
}
/* Rounding decision at the cut, honoring the C99 rounding mode (glibc printf
   does; quickjs's toFixed probes FE_DOWNWARD/FE_TONEAREST through snprintf to
   settle ties, so ties-to-even-always broke (1.005).toFixed(2)). `neg` = value
   sign, `d` = first dropped digit, `rest` = nonzero digits beyond it, `odd` =
   last kept digit is odd. The expansion is exact, so every test is exact. */
static int __crtl_round_carry(int neg, int d, int rest, int odd) {
  int mode = __pxx_fegetround();
  if (mode == 0x400) return neg && (d > 0 || rest);     /* FE_DOWNWARD  */
  if (mode == 0x800) return (!neg) && (d > 0 || rest);  /* FE_UPWARD    */
  if (mode == 0xc00) return 0;                          /* FE_TOWARDZERO */
  if (d > 5) return 1;                                  /* FE_TONEAREST */
  if (d == 5) { if (rest) return 1; return odd; }       /* tie -> even  */
  return 0;
}

/* Extract `want` correctly rounded significant digits into dg[] (MSB first);
   *pe10 = decimal exponent of the first digit (d.ddd * 10^e form). Rounds to
   nearest; an exactly-half tail rounds the last kept digit to even (the
   expansion is exact, so the tie test is exact too). */
static void __crtl_dexp_sig(const struct __crtl_dexp *x, int want, int neg,
                            char *dg, int *pe10) {
  int hi, i, p, d, carry;
  if (x->ni == 1 && x->di[0] == 0 && x->nf == 0) {
    for (i = 0; i < want; i++) dg[i] = '0';
    *pe10 = 0; return;
  }
  if (x->ni > 1 || x->di[0] != 0) hi = x->ni - 1;
  else { hi = 0; while (hi < x->nf && x->df[hi] == 0) hi++; hi = -(hi + 1); }
  for (i = 0; i < want; i++) dg[i] = (char)('0' + __crtl_dexp_at(x, hi - i));
  p = hi - want;                                        /* first dropped pos */
  d = __crtl_dexp_at(x, p);
  carry = __crtl_round_carry(neg, d, __crtl_dexp_rest(x, p),
                             (dg[want - 1] - '0') & 1);
  for (i = want - 1; carry && i >= 0; i--) {
    if (dg[i] == '9') dg[i] = '0';
    else { dg[i]++; carry = 0; }
  }
  if (carry) { dg[0] = '1'; hi++; }                     /* 999.. -> 1000.. */
  *pe10 = hi;
}

/* IEEE double -> decimal in fixed ('f') notation with `prec` fraction digits.
   Returns the length written. Handles sign, nan, inf. Digits come from the
   exact expansion above (round-to-nearest, ties-to-even at the cut). */
static void __crtl_memcpy_bits(void *d, const void *sp, unsigned long n) {
  unsigned char *a = (unsigned char *)d; const unsigned char *b = (const unsigned char *)sp;
  while (n--) *a++ = *b++;
}

/* %a / %A: the C99 hex-float form, [-]0xh.hhhhp[+-]d.

   This existed as an UNKNOWN conversion, which did two bad things: it printed
   the literal "%a", and -- much worse -- it did not consume the double. On
   x86-64 that was invisible, because doubles arrive in their own register save
   area, so the following %d and %s still read the right slots. On i386 and
   arm32, where varargs walk the stack, the unconsumed double shifted everything
   after it and `printf("[%a] %s", 0.5, "x")` SEGFAULTED on a garbage pointer.

   Rules read off a gcc build rather than from the standard's prose, because
   several are not what you would guess:
     - the exponent is the BINARY one, always signed, never zero-padded: p+0
     - zero is 0x0p+0 (and -0x0p+0), not 0x0p-1023
     - a subnormal keeps a 0 leading digit and exponent -1022:
       0x0.0000000000001p-1022 -- it is NOT renormalised
     - with no precision, trailing zero nibbles are trimmed away entirely,
       leaving 0x1p+0 rather than 0x1.0000000000000p+0
     - with a precision, rounding can carry INTO the leading digit and it stays
       there: %.0a of 0.1 is 0x2p-4, not 0x1p-3
     - a precision past 13 pads with zeros (%.20a) */
static int __crtl_atoa(char *out, double v, int prec, int upper, int alt) {
  const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  unsigned long long bits;
  int i, o = 0, e2, lead, nib[13], keep, carry, any;
  int expneg, ev;
  char ebuf[8]; int en = 0;

  __crtl_memcpy_bits(&bits, &v, sizeof bits);

  if (bits >> 63) out[o++] = '-';
  bits &= 0x7FFFFFFFFFFFFFFFull;

  /* inf / nan keep the same spelling the other float conversions use */
  if ((bits >> 52) == 0x7FF) {
    const char *t = (bits & 0xFFFFFFFFFFFFFull) ? (upper ? "NAN" : "nan")
                                                : (upper ? "INF" : "inf");
    if (!(bits & 0xFFFFFFFFFFFFFull) || 1) { while (*t) out[o++] = *t++; }
    out[o] = 0; return o;
  }

  e2 = (int)(bits >> 52);
  if (e2 == 0) { lead = 0; e2 = -1022; }        /* zero and subnormals */
  else         { lead = 1; e2 -= 1023; }
  if (bits == 0) e2 = 0;                         /* exactly zero: 0x0p+0 */

  for (i = 0; i < 13; i++) nib[i] = (int)((bits >> (48 - 4 * i)) & 0xF);

  keep = (prec < 0) ? 13 : (prec > 13 ? 13 : prec);

  if (prec >= 0 && keep < 13) {
    /* round to `keep` nibbles, half-to-even on the exact remainder */
    int up = 0;
    if (nib[keep] > 8) up = 1;
    else if (nib[keep] == 8) {
      int rest = 0;
      for (i = keep + 1; i < 13; i++) if (nib[i]) { rest = 1; break; }
      up = rest ? 1 : ((keep > 0 ? nib[keep - 1] : lead) & 1);
    }
    if (up) {
      carry = 1;
      for (i = keep - 1; i >= 0 && carry; i--) {
        nib[i] += 1;
        if (nib[i] < 16) carry = 0; else nib[i] = 0;
      }
      /* a carry out of the fraction lands on the leading digit and STAYS
         there -- glibc does not renormalise, so %.0a of 0.1 is 0x2p-4 */
      if (carry) lead += 1;
    }
  }

  out[o++] = '0'; out[o++] = upper ? 'X' : 'x';
  out[o++] = digits[lead];

  if (prec < 0) {                       /* trim trailing zero nibbles */
    any = 0;
    for (i = 12; i >= 0; i--) if (nib[i]) { any = i + 1; break; }
    keep = any;
  }
  if (keep > 0 || alt) {
    out[o++] = '.';
    for (i = 0; i < keep; i++) out[o++] = digits[i < 13 ? nib[i] : 0];
    if (prec > 13) for (i = 13; i < prec; i++) out[o++] = '0';
  }

  out[o++] = upper ? 'P' : 'p';
  expneg = e2 < 0; ev = expneg ? -e2 : e2;
  if (ev == 0) ebuf[en++] = '0';
  while (ev) { ebuf[en++] = (char)('0' + ev % 10); ev /= 10; }
  out[o++] = expneg ? '-' : '+';
  while (en) out[o++] = ebuf[--en];

  out[o] = 0;
  return o;
}

static int __crtl_ftoa(char *out, double v, int prec) {
  static struct __crtl_dexp X;   /* ~1.5KB — keep off the stack */
  int n = 0, i, neg = 0, hi, p, d, carry;
  if (prec > 200) prec = 200;    /* keep the caller's fbuf bound (309+1+prec) */
  /* glibc parity: negative-signed NaN prints "-nan"; -0.0 prints "-0" */
  if (v != v) {
    if (*(unsigned long long *)&v >> 63) { out[n++] = '-'; }
    out[n++] = 'n'; out[n++] = 'a'; out[n++] = 'n';
    return n;
  }
  if (v < 0.0 || (v == 0.0 && (*(unsigned long long *)&v >> 63))) { neg = 1; v = -v; }
  if (v > 1.7976931348623157e308) {
    if (neg) out[n++] = '-';
    out[n++] = 'i'; out[n++] = 'n'; out[n++] = 'f';
    return n;
  }
  __crtl_dexp_init(&X, v);
  /* round the expansion at fraction position `prec` (position -prec) */
  p = -prec - 1;                                        /* first dropped pos */
  d = __crtl_dexp_at(&X, p);
  carry = __crtl_round_carry(neg, d, __crtl_dexp_rest(&X, p),
                             __crtl_dexp_at(&X, p + 1) & 1);
  /* apply the carry by adding 1 at position -prec (decimal add) */
  if (carry) {
    if (X.nf < prec) {               /* materialise the implicit zero tail */
      for (i = X.nf; i < prec && i < CRTL_DDF; i++) X.df[i] = 0;
      if (prec <= CRTL_DDF) X.nf = prec;
    }
    i = prec - 1;                    /* df index of position -prec */
    while (i >= 0) {
      if (X.df[i] == 9) { X.df[i] = 0; i--; }
      else { X.df[i]++; break; }
    }
    if (i < 0) {                     /* carried into the integer part */
      i = X.ni - 1;
      while (i >= 0) {
        if (X.di[i] == 9) { X.di[i] = 0; i--; }
        else { X.di[i]++; break; }
      }
      if (i < 0 && X.ni < CRTL_DDI) {
        for (i = X.ni; i > 0; i--) X.di[i] = X.di[i - 1];
        X.di[0] = 1; X.ni++;
      }
    }
  }
  if (neg) out[n++] = '-';
  hi = X.ni;
  for (i = 0; i < hi; i++) out[n++] = (char)('0' + X.di[i]);
  if (prec > 0) {
    out[n++] = '.';
    for (i = 0; i < prec; i++)
      out[n++] = (char)('0' + ((i < X.nf) ? X.df[i] : 0));
  }
  return n;
}

/* 10^k for 0 <= k <= 22, exact (see the strtod note in stdlib.c: repeated
   multiplication by 10.0 stays exact up to 1e22, and a static double table
   would trip the C global float-array init gap). */
static double __crtl_p10(int k) {
  double f = 1.0;
  while (k > 0) { f = f * 10.0; k--; }
  return f;
}

/* IEEE double -> 'g' notation: `prec` significant digits, shortest of %e/%f with
   trailing zeros stripped (the C %g rules lua's "%.14g" relies on). Returns the
   length written.

   Digit extraction is integer-based: the old repeated /10 normalisation
   accumulated rounding drift, so exact values leaked long tails
   ("100.125" printed as 100.12499999999999 at %1.15g — the cJSON red).
   Now: find the decimal exponent by COMPARING against exact powers of ten
   (the value itself is never mutated), scale once by an exact power into an
   integer mantissa of `prec` digits (one correctly-rounded op for the whole
   normal range), and expand that integer. */
static int __crtl_gtoa(char *out, double v, int prec, int upper, int force_exp) {
  static struct __crtl_dexp GX;  /* ~1.5KB — keep off the stack */
  int n = 0, i, e, neg = 0, dotpos;
  double a;
  char digits[128];
  int nd;
  /* glibc parity: negative-signed NaN prints "-nan"; -0.0 prints "-0" */
  if (v != v) {
    if (*(unsigned long long *)&v >> 63) { out[n++] = '-'; }
    out[n++] = 'n'; out[n++] = 'a'; out[n++] = 'n';
    return n;
  }
  if (prec <= 0) prec = 1;
  if (prec > 120) prec = 120;
  if (v < 0.0 || (v == 0.0 && (*(unsigned long long *)&v >> 63))) { neg = 1; a = -v; } else a = v;
  if (a > 1.7976931348623157e308) {
    if (neg) out[n++] = '-';
    out[n++] = 'i'; out[n++] = 'n'; out[n++] = 'f';
    return n;
  }
  /* exact expansion -> prec correctly rounded significant digits (see the
     __crtl_dexp engine above; the old scaled-multiply extraction was off by
     one in the 16th/17th digit — the quickjs Math.* 1-ulp tails) */
  if (a != 0.0) {
    __crtl_dexp_init(&GX, a);
    __crtl_dexp_sig(&GX, prec, neg, digits, &e);
  } else {
    for (i = 0; i < prec; i++) digits[i] = '0';
    e = 0;
  }
  nd = prec;
  if (neg) out[n++] = '-';
  if (force_exp || e < -4 || e >= prec) {
    /* exponential: d.dddde±XX. %g strips trailing mantissa zeros; %e keeps them. */
    if (!force_exp) while (nd > 1 && digits[nd - 1] == '0') nd--;
    out[n++] = digits[0];
    if (nd > 1) { out[n++] = '.'; for (i = 1; i < nd; i++) out[n++] = digits[i]; }
    out[n++] = upper ? 'E' : 'e';
    if (e < 0) { out[n++] = '-'; e = -e; } else out[n++] = '+';
    if (e < 10) out[n++] = '0';
    n += __crtl_utoa(out + n, (unsigned long)e, 10, 0);
  } else {
    /* fixed: place the decimal point after digit index e */
    dotpos = e + 1;                     /* digits before the point */
    /* strip trailing zeros that fall after the decimal point */
    while (nd > dotpos && nd > 1 && digits[nd - 1] == '0') nd--;
    if (dotpos <= 0) {
      out[n++] = '0'; out[n++] = '.';
      for (i = 0; i < -dotpos; i++) out[n++] = '0';
      for (i = 0; i < nd; i++) out[n++] = digits[i];
    } else {
      for (i = 0; i < nd; i++) {
        if (i == dotpos) out[n++] = '.';
        out[n++] = digits[i];
      }
      for (; i < dotpos; i++) out[n++] = '0';   /* integer pad if nd < dotpos */
    }
  }
  return n;
}

#if defined(__x86_64__)
/* ---- %Lf %Le %Lg %La at 80 bits --------------------------------------------
   The value is N * 10^-k exactly: N = m * 2^e in words of nine decimal digits
   (k = 0), or m * 5^k for a negative e. 5^16445 has 11,495 digits, and
   rounding far left of the first one (%.0Lf of 1e-4950L) reaches position
   16,445. */
struct __crtl_ldexpn { int n, k; unsigned int w[1836]; };

static void __crtl_ldx_mul(struct __crtl_ldexpn *x, unsigned int f) {
  unsigned long long c = 0;
  int i;
  for (i = 0; i < x->n; i++) { c += (unsigned long long)x->w[i] * f; x->w[i] = (unsigned int)(c % 1000000000u); c /= 1000000000u; }
  while (c) { x->w[x->n++] = (unsigned int)(c % 1000000000u); c /= 1000000000u; }
}

static const unsigned int __crtl_ldx_p10[9] = { 1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000 };

/* the digit at decimal position p (0 = units) */
static int __crtl_ldx_at(const struct __crtl_ldexpn *x, int p) {
  p += x->k;
  if (p < 0 || p >= x->n * 9) return 0;
  return (int)(x->w[p / 9] / __crtl_ldx_p10[p % 9] % 10);
}

/* the position of the first nonzero digit (0 for zero) */
static int __crtl_ldx_top(const struct __crtl_ldexpn *x) {
  int p = x->n * 9 - 1 - x->k;
  if (x->n == 0) return 0;
  while (__crtl_ldx_at(x, p) == 0) p--;
  return p;
}

/* round to nearest (or as fegetround says) with position p the last one kept */
static void __crtl_ldx_round(struct __crtl_ldexpn *x, int p, int neg) {
  int i, q = p + x->k, rest = 0;
  unsigned int c;
  if (q <= 0) return;                          /* nothing below p */
  for (i = 0; i < (q - 1) / 9 && i < x->n && !rest; i++) rest = x->w[i] != 0;
  if ((q - 1) / 9 < x->n && !rest) rest = x->w[(q - 1) / 9] % __crtl_ldx_p10[(q - 1) % 9] != 0;
  if (!__crtl_round_carry(neg, __crtl_ldx_at(x, p - 1), rest, __crtl_ldx_at(x, p) & 1)) return;
  while (x->n <= q / 9) x->w[x->n++] = 0;
  c = __crtl_ldx_p10[q % 9];
  for (i = q / 9; c; i++) {
    if (i == x->n) x->w[x->n++] = 0;
    x->w[i] += c; c = 0;
    if (x->w[i] >= 1000000000u) { x->w[i] -= 1000000000u; c = 1; }
  }
}

/* out holds 5000 characters more than prec */
static int __crtl_ldfmt(char *out, long double v, int prec, int k, int alt) {
  struct __crtl_ldexpn x;
  unsigned long long m = *(unsigned long long *)&v;
  int se = ((unsigned short *)&v)[4], e = se & 0x7FFF, neg = se >> 15;
  int up = k < 'a', n = 0, i, top, dig, ex;
  const char *t;
  k |= 0x20;
  if (neg) out[n++] = '-';
  if (e == 0x7FFF) {
    t = (m << 1) ? (up ? "NAN" : "nan") : (up ? "INF" : "inf");
    while (*t) out[n++] = *t++;
    return n;
  }

  if (k == 'a') {              /* the leading digit is the mantissa's top four bits */
    unsigned int lead = (unsigned int)(m >> 60);
    e = m == 0 ? 0 : (e ? e : 1) - 16386;
    m <<= 4;
    if (prec >= 0 && prec < 15) {
      int d = prec ? (int)(m >> (64 - 4 * prec)) & 15 : (int)lead;
      unsigned long long low = m << (4 * prec);
      int h = (int)(low >> 60);
      /* half a hexadecimal digit is 8, a decimal one 5 */
      h = h > 8 ? 6 : h == 8 ? 5 : h ? 1 : 0;
      m -= low >> (4 * prec);
      if (__crtl_round_carry(neg, h, (low << 4) != 0, d & 1)) {
        if (prec) { unsigned long long u = 1ULL << (64 - 4 * prec); m += u; if (m < u) lead++; }
        else lead++;
        if (lead == 16) { lead = 1; e += 4; }
      }
    }
    if (prec < 0) { prec = 0; while (prec < 16 && (prec ? m << (4 * prec) : m)) prec++; if (prec == 16) prec = 15; }
    t = up ? "0123456789ABCDEF" : "0123456789abcdef";
    out[n++] = '0'; out[n++] = up ? 'X' : 'x'; out[n++] = t[lead];
    if (prec || alt) out[n++] = '.';
    for (i = 0; i < prec; i++) { out[n++] = t[m >> 60]; m <<= 4; }
    out[n++] = up ? 'P' : 'p';
    if (e < 0) { out[n++] = '-'; e = -e; } else out[n++] = '+';
    return n + __crtl_utoa(out + n, (unsigned long)e, 10, 0);
  }

  x.n = 0; x.k = 0;
  if (m) {
    e = (e ? e : 1) - 16446;
    while (e < 0 && !(m & 1)) { m >>= 1; e++; }
    while (m) { x.w[x.n++] = (unsigned int)(m % 1000000000u); m /= 1000000000u; }
    if (e < 0) {
      x.k = -e;
      for (; e <= -13; e += 13) __crtl_ldx_mul(&x, 1220703125u);
      while (e++ < 0) __crtl_ldx_mul(&x, 5);
    } else {
      for (; e >= 29; e -= 29) __crtl_ldx_mul(&x, 1u << 29);
      if (e) __crtl_ldx_mul(&x, 1u << e);
    }
  }
  if (prec < 0) prec = 6;
  top = __crtl_ldx_top(&x);
  if (k == 'g') {
    if (prec == 0) prec = 1;
    __crtl_ldx_round(&x, top - prec + 1, neg);
    top = __crtl_ldx_top(&x);
    if (top < -4 || top >= prec) { k = 'e'; prec--; } else { k = 'f'; prec -= 1 + top; }
    if (!alt) while (prec > 0 && __crtl_ldx_at(&x, (k == 'e' ? top : 0) - prec) == 0) prec--;
  } else {
    __crtl_ldx_round(&x, (k == 'e' ? top : 0) - prec, neg);
    top = __crtl_ldx_top(&x);
  }
  ex = top;
  if (k == 'f' && top < 0) top = 0;
  dig = k == 'e' ? top : 0;                    /* the digit before the point */
  for (i = top; i >= dig; i--) out[n++] = (char)('0' + __crtl_ldx_at(&x, i));
  if (prec > 0 || alt) out[n++] = '.';
  for (i = 1; i <= prec; i++) out[n++] = (char)('0' + __crtl_ldx_at(&x, dig - i));
  if (k == 'e') {
    out[n++] = up ? 'E' : 'e';
    if (ex < 0) { out[n++] = '-'; ex = -ex; } else out[n++] = '+';
    if (ex < 10) out[n++] = '0';
    n += __crtl_utoa(out + n, (unsigned long)ex, 10, 0);
  }
  return n;
}
#endif

/* wc as the locale's multibyte character for %ls and %lc: its length, or -1
   (EILSEQ). wchar.c's wcrtomb, without linking wchar.c into every printf. */
static int __crtl_wput(char *b, unsigned int wc) {
  if (wc < 0x80) { b[0] = (char)wc; return 1; }
  if (!__crtl_utf8() || wc > 0x10ffff || (wc >= 0xd800 && wc < 0xe000)) { errno = EILSEQ; return -1; }
  if (wc < 0x800) { b[0] = (char)(0xc0 | wc >> 6); b[1] = (char)(0x80 | (wc & 63)); return 2; }
  if (wc < 0x10000) {
    b[0] = (char)(0xe0 | wc >> 12); b[1] = (char)(0x80 | (wc >> 6 & 63)); b[2] = (char)(0x80 | (wc & 63));
    return 3;
  }
  b[0] = (char)(0xf0 | wc >> 18); b[1] = (char)(0x80 | (wc >> 12 & 63));
  b[2] = (char)(0x80 | (wc >> 6 & 63)); b[3] = (char)(0x80 | (wc & 63));
  return 4;
}

/* Core formatter. Writes into buf[0..cap-1] (always NUL-terminates when cap>0),
   and returns the number of chars that WOULD have been written (C99 snprintf
   semantics), so callers can detect truncation. */
static int __crtl_vformat(char *buf, size_t cap, const char *fmt, va_list ap) {
  size_t o = 0;
  int i = 0;
  char c;

  while (fmt[i]) {
    c = fmt[i++];
    if (c != '%') {
      if (o + 1 < cap) buf[o] = c;
      o++;
      continue;
    }

    /* flags */
    int left = 0, zero = 0, plus = 0, space = 0, alt = 0;
    int flagging = 1;
    while (flagging) {
      switch (fmt[i]) {
        case '-': left = 1; i++; break;
        case '0': zero = 1; i++; break;
        case '+': plus = 1; i++; break;
        case ' ': space = 1; i++; break;
        case '#': alt = 1; i++; break;
        /* POSIX `'`: group the integer digits with the locale's
           thousands_sep. Every locale crtl has (C, and the UTF-8 ctype
           ones) reports thousands_sep "" in localeconv, so the grouping is
           by nothing -- glibc's output in those same locales. It was not a
           flag at all: the directive printed literally WITHOUT consuming its
           argument, so every later argument shifted (a `%'d` then `%s`
           segfaulted), and xz's run-time probe of `%'u` read it as broken. */
        case '\'': i++; break;
        default: flagging = 0; break;
      }
    }

    /* width (number or '*') */
    int width = 0;
    if (fmt[i] == '*') { width = va_arg(ap, int); i++; if (width < 0) { left = 1; width = -width; } }
    else while (fmt[i] >= '0' && fmt[i] <= '9') { width = width * 10 + (fmt[i] - '0'); i++; }

    /* precision (number or '*') */
    int prec = -1;
    if (fmt[i] == '.') {
      i++;
      prec = 0;
      if (fmt[i] == '*') { prec = va_arg(ap, int); i++; if (prec < 0) prec = -1; }
      else while (fmt[i] >= '0' && fmt[i] <= '9') { prec = prec * 10 + (fmt[i] - '0'); i++; }
    }

    /* length modifiers. `ll` MUST be honoured, not merely counted: on ILP32 a
       `long` is 32 bits, so reading a %llx argument with va_arg(ap, long) took
       only the low half AND left the high half in the varargs slot, which the
       NEXT conversion then consumed — one wrong value plus every later argument
       shifted (bug-crtl-printf-ll-ilp32). On LP64 long == long long, which is why
       this went unnoticed. `L` (long double) reads a LONG DOUBLE vararg: on
       x86-64/i386 that is the 80-bit x87 type, passed in memory, so reading a
       double there took the wrong slot (c-testsuite 00204; only x86-64 formats
       it at 80 bits, __crtl_ldfmt). bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc */
    /* z (size_t) and t (ptrdiff_t) are long-sized, j (intmax_t) is long
       long. They used to be consumed and IGNORED, so %zu read an int: 32 bits
       of a 64-bit size_t (gcc 14's string::max_size() printed 4294967295).
       h and hh narrow the promoted int, as C99 7.19.6.1 says: %hu of
       (unsigned short)-1 is 65535, %hhd of (signed char)200 is -56. */
    int lng = 0, ldbl = 0, sh = 0;
    while (fmt[i] == 'l' || fmt[i] == 'h' || fmt[i] == 'z' || fmt[i] == 'j' ||
           fmt[i] == 't' || fmt[i] == 'L') {
      if (fmt[i] == 'l') lng++;
      if (fmt[i] == 'L') ldbl = 1;
      if (fmt[i] == 'h') sh++;
      if (fmt[i] == 'z' || fmt[i] == 't') lng = (sizeof(long) == sizeof(long long)) ? 2 : 1;
      if (fmt[i] == 'j') lng = 2;
      i++;
    }

    char k = fmt[i++];
    if (k == 'S') { k = 's'; lng = 1; }      /* XSI: %S is %ls, %C is %lc */
    else if (k == 'C') { k = 'c'; lng = 1; }
    const wchar_t *ws = 0;    /* a %ls argument; nl is its length in bytes */

    char num[32];
    char one[5];
    char fbuf[560];   /* %f of DBL_MAX = 309 integer digits + '.' + prec (exact engine) */
    const char *s = 0;
    int nl = 0;          /* significant length of s */
    int neg = 0;
    const char *prefix = 0;
    int preflen = 0;
    unsigned long long uv;
    long long sv;

    if (k == 'd' || k == 'i') {
      if (lng >= 2) sv = va_arg(ap, long long);
      else if (lng == 1) sv = va_arg(ap, long);
      else sv = (long long)va_arg(ap, int);
      if (!lng && sh == 1) sv = (short)sv;
      else if (!lng && sh >= 2) sv = (signed char)sv;
      if (sv < 0) { neg = 1; uv = (unsigned long long)(-sv); } else uv = (unsigned long long)sv;
      nl = __crtl_utoa(num, uv, 10, 0);
      s = num;
      if (neg) { prefix = "-"; preflen = 1; }
      else if (plus) { prefix = "+"; preflen = 1; }
      else if (space) { prefix = " "; preflen = 1; }
    } else if (k == 'u') {
      if (lng >= 2) uv = va_arg(ap, unsigned long long);
      else if (lng == 1) uv = va_arg(ap, unsigned long);
      else uv = (unsigned long long)va_arg(ap, unsigned int);
      if (!lng && sh == 1) uv = (unsigned short)uv;
      else if (!lng && sh >= 2) uv = (unsigned char)uv;
      nl = __crtl_utoa(num, uv, 10, 0); s = num;
    } else if (k == 'x' || k == 'X') {
      if (lng >= 2) uv = va_arg(ap, unsigned long long);
      else if (lng == 1) uv = va_arg(ap, unsigned long);
      else uv = (unsigned long long)va_arg(ap, unsigned int);
      if (!lng && sh == 1) uv = (unsigned short)uv;
      else if (!lng && sh >= 2) uv = (unsigned char)uv;
      nl = __crtl_utoa(num, uv, 16, k == 'X'); s = num;
      if (alt && uv != 0) { prefix = (k == 'X') ? "0X" : "0x"; preflen = 2; }
    } else if (k == 'o') {
      if (lng >= 2) uv = va_arg(ap, unsigned long long);
      else if (lng == 1) uv = va_arg(ap, unsigned long);
      else uv = (unsigned long long)va_arg(ap, unsigned int);
      if (!lng && sh == 1) uv = (unsigned short)uv;
      else if (!lng && sh >= 2) uv = (unsigned char)uv;
      nl = __crtl_utoa(num, uv, 8, 0); s = num;
      /* C99 7.19.6.1: '#' on %o increases the precision so the FIRST digit is
         a zero -- `%#o` of 8 is "010". Only IF it is not already zero: the
         value 0 renders as "0", which already satisfies the rule, so `%#o` of
         0 stays "0" and does not become "00". */
      if (alt && prec <= nl && num[0] != '0') prec = nl + 1;
    } else if (k == 'p') {
      uv = (unsigned long long)(unsigned long)va_arg(ap, void *);
      if (uv == 0) {
        /* glibc renders a null pointer as "(nil)", and the gcc oracle we diff
           against IS glibc -- so `0x0` here makes every C program that prints a
           null pointer show up as a divergence that has to be eyeballed and
           dismissed. %p's representation is implementation-defined (musl prints
           0x0 too), so this is oracle agreement, not correctness.
           compat-c-printf-p-of-null-prints-0x0-not-nil

           It leaves the NUMERIC path rather than just swapping the digits,
           because glibc treats this as a plain string and the two remaining
           knobs both disagree otherwise -- measured, not assumed:
             %010p -> "     (nil)"  the '0' flag is ignored, not applied
             %.3p  -> "(nil)"       precision neither pads nor truncates
           Clearing prec is what keeps the integer-precision block below from
           claiming this conversion; clearing zero is what keeps the field pad
           spaces. Width still applies, left-justify still applies, both via the
           ordinary string path. */
        s = "(nil)"; nl = 5;
        prefix = ""; preflen = 0;
        zero = 0; prec = -1;
      } else {
        nl = __crtl_utoa(num, uv, 16, 0); s = num;
        prefix = "0x"; preflen = 2;
      }
    } else if (k == 'c' && lng) {
      nl = __crtl_wput(one, va_arg(ap, unsigned int)); s = one;
      if (nl < 0) return -1;
    } else if (k == 's' && lng) {
      /* it was read as a char *, and printed its first letter */
      ws = va_arg(ap, const wchar_t *);
      if (ws == 0) { s = "(null)"; nl = prec >= 0 && prec < 6 ? 0 : 6; }   /* all or nothing, as glibc */
      else {
        int wi, wn;
        /* the precision counts bytes, and never splits a character */
        for (wi = 0; (prec < 0 || nl < prec) && ws[wi]; wi++) {
          wn = __crtl_wput(one, (unsigned int)ws[wi]);
          if (wn < 0) return -1;
          if (prec >= 0 && nl + wn > prec) break;
          nl += wn;
        }
      }
    } else if (k == 'c') {
      one[0] = (char)va_arg(ap, int); one[1] = 0; s = one; nl = 1;
    } else if (k == 's') {
      s = va_arg(ap, const char *);
      if (s == 0) s = prec >= 0 && prec < 6 ? "" : "(null)";   /* as glibc */
      while ((prec < 0 || nl < prec) && s[nl]) nl++;   /* no terminator needed within the precision */
    } else if (k == 'm') {
      /* glibc's %m: strerror(errno), and it consumes NO ARGUMENT. That is the
         load-bearing half. This conversion previously fell through to the
         unknown-conversion path, which emits "%m" verbatim -- so every busybox
         error message came out with a literal "%m" where the reason should be
         (`can't fork: %m'), and busybox reaches it through bb_perror_msg, which
         is how essentially EVERY errno-carrying diagnostic in that corpus is
         written. Found attempting busybox ash for rung 2: the shell's real
         failure was unreadable until this worked, so the bug was costing
         diagnosis on OTHER bugs rather than costing output of its own.

         Taking a vararg here would be the worse defect and is the reason this
         sits beside %% rather than beside %s: errno is read from the global,
         and consuming an argument would shift every later specifier by one --
         the same desync this file already carries two other comments about. */
      s = strerror(errno);
      if (s == 0) s = "(null)";
      while (s[nl]) nl++;
      if (prec >= 0 && prec < nl) nl = prec;   /* width/precision as for %s */
    } else if (k == 'n') {
      void *np = va_arg(ap, void *);
      if (lng >= 2) *(long long *)np = (long long)o;
      else if (lng == 1) *(long *)np = (long)o;
      else if (sh >= 2) *(signed char *)np = (signed char)o;
      else if (sh == 1) *(short *)np = (short)o;
      else *(int *)np = (int)o;
      continue;
    } else if (k == '%') {
      one[0] = '%'; one[1] = 0; s = one; nl = 1;
#if defined(__x86_64__)
    } else if (ldbl && ((k | 0x20) == 'a' || ((k | 0x20) >= 'e' && (k | 0x20) <= 'g'))) {
      char *lb = __builtin_alloca(5000 + (prec > 0 ? prec : 6));
      nl = __crtl_ldfmt(lb, va_arg(ap, long double), prec, k, alt);
      s = lb;
#endif
    } else if (k == 'a' || k == 'A') {
      /* hex float. Consuming the double here is not optional: falling through
         to the unknown-conversion path left it on the stack and crashed every
         32-bit target on the NEXT specifier. */
      double dv = ldbl ? (double)va_arg(ap, long double) : va_arg(ap, double);
      nl = __crtl_atoa(fbuf, dv, prec, k == 'A', alt);
      s = fbuf;
    } else if (k == 'f' || k == 'F' || k == 'e' || k == 'E' || k == 'g' || k == 'G') {
      /* float: read the double vararg (now arrives via the GP save area) and
         render. %f fixed (default prec 6); %g significant digits (default 6),
         shortest of %e/%f with trailing zeros stripped — the form lua's
         "%.14g" needs. %e shares the g path with a forced exponent prec. */
      double dv = ldbl ? (double)va_arg(ap, long double) : va_arg(ap, double);
      if (k == 'g' || k == 'G') {
        nl = __crtl_gtoa(fbuf, dv, prec < 0 ? 6 : (prec == 0 ? 1 : prec), k == 'G', 0);
      } else if (k == 'e' || k == 'E') {
        /* %e: always exponential, prec+1 significant digits so the mantissa shows
           exactly `prec` fraction digits. */
        nl = __crtl_gtoa(fbuf, dv, (prec < 0 ? 6 : prec) + 1, k == 'E', 1);
      } else {
        nl = __crtl_ftoa(fbuf, dv, prec < 0 ? 6 : prec);
      }
      s = fbuf;
    } else {
      /* unknown conversion: emit verbatim */
      if (o + 1 < cap) buf[o] = '%'; o++;
      if (o + 1 < cap) buf[o] = k; o++;
      continue;
    }

    /* '+' and ' ' apply to the SIGNED conversions, and the float ones were left
       out: %+f printed "1.500000" where every other libc prints "+1.500000".
       The float formatters emit their own '-', so the flag is applied only when
       the rendered text does not already start with one. */
    if ((k=='f'||k=='F'||k=='e'||k=='E'||k=='g'||k=='G'||k=='a'||k=='A')
        && nl > 0 && s[0] != '-' && preflen == 0) {
      if (plus) { prefix = "+"; preflen = 1; }
      else if (space) { prefix = " "; preflen = 1; }
    }
    /* ...and that '-' is part of the BODY, so the zero padding below went in
       front of it: `%07.2f` of -3.14 printed "00-3.14" where glibc prints
       "-003.14" (toybox `seq -w -2 19 120' printed "0-2"). Lift it into the
       prefix, which is written before the zeros. */
    if ((k=='f'||k=='F'||k=='e'||k=='E'||k=='g'||k=='G'||k=='a'||k=='A')
        && nl > 0 && s[0] == '-' && preflen == 0) {
      prefix = "-"; preflen = 1; s++; nl--;
    }
    /* glibc pads inf and nan with SPACES whatever the '0' flag says, and
       ignores '0' for %s and %c. */
    if ((k=='f'||k=='F'||k=='e'||k=='E'||k=='g'||k=='G'||k=='a'||k=='A')
        && nl > 0 && (s[0]=='i'||s[0]=='I'||s[0]=='n'||s[0]=='N'))
      zero = 0;
    if (k == 's' || k == 'c') zero = 0;

    /* integer precision: minimum digit count (zero-pad the number, not the field) */
    int zpad = 0;
    if ((k=='d'||k=='i'||k=='u'||k=='x'||k=='X'||k=='o'||k=='p') && prec >= 0) {
      zero = 0;                       /* '0' flag ignored when precision given */
      /* C99 7.19.6.1: a precision of 0 with a VALUE of 0 produces no
         characters at all -- `%.0d` of 0 is the empty string, not "0". The
         sign/prefix, if any, still goes out. */
      if (prec == 0 && nl == 1 && s[0] == '0') nl = 0;
      if (prec > nl) zpad = prec - nl;
    }

    int bodylen = preflen + zpad + nl;
    int pad = width - bodylen;
    int p;

    /* leading spaces (right-justified, space pad) */
    if (!left && !zero) for (p = 0; p < pad; p++) { if (o + 1 < cap) buf[o] = ' '; o++; }
    /* sign / 0x prefix */
    for (p = 0; p < preflen; p++) { if (o + 1 < cap) buf[o] = prefix[p]; o++; }
    /* zero pad (field width, '0' flag) */
    if (!left && zero) for (p = 0; p < pad; p++) { if (o + 1 < cap) buf[o] = '0'; o++; }
    /* precision zeros (number minimum digits) */
    for (p = 0; p < zpad; p++) { if (o + 1 < cap) buf[o] = '0'; o++; }
    /* body */
    if (ws) {
      int q, wn;
      for (p = 0; p < nl; p += wn) {
        wn = __crtl_wput(one, (unsigned int)*ws++);
        for (q = 0; q < wn; q++) { if (o + 1 < cap) buf[o] = one[q]; o++; }
      }
    } else
    for (p = 0; p < nl; p++) { if (o + 1 < cap) buf[o] = s[p]; o++; }
    /* trailing spaces (left-justified) */
    if (left) for (p = 0; p < pad; p++) { if (o + 1 < cap) buf[o] = ' '; o++; }
  }

  if (cap > 0) {
    if (o < cap) buf[o] = 0; else buf[cap - 1] = 0;
  }
  return (int)o;
}

/* ---- buffer entry points (no syscall — exercisable in isolation) ---------- */

int vsnprintf(char *s, size_t n, const char *fmt, va_list ap) {
  return __crtl_vformat(s, n, fmt, ap);
}

int snprintf(char *s, size_t n, const char *fmt, ...) {
  va_list ap; int r;
  va_start(ap, fmt);
  r = __crtl_vformat(s, n, fmt, ap);
  va_end(ap);
  return r;
}

int vsprintf(char *s, const char *fmt, va_list ap) {
  /* no bound — use a very large cap (caller owns a big-enough buffer) */
  return __crtl_vformat(s, (size_t)-1, fmt, ap);
}

int sprintf(char *s, const char *fmt, ...) {
  va_list ap; int r;
  va_start(ap, fmt);
  r = __crtl_vformat(s, (size_t)-1, fmt, ap);
  va_end(ap);
  return r;
}

/* asprintf/vasprintf — GNU, not C99, but busybox's libbb and a lot of other
   real code call them. Measure with a cap of 0 (which __crtl_vformat handles
   without touching the buffer, so NULL is a legal destination there), then
   format for real into an exact-fit allocation.

   The ap is consumed by the measuring pass, so the second pass needs a FRESH
   one: vasprintf's caller owns the original and cannot be asked to reset it,
   hence the va_copy. Getting this wrong reads garbage on the second pass on
   every ABI where va_list is an array type.

   On failure *strp is set to NULL and -1 returned, which is glibc's behaviour;
   the standard leaves it undefined and callers in the wild rely on glibc's. */
int vasprintf(char **strp, const char *fmt, va_list ap) {
  va_list ap2;
  int n;
  char *buf;

  va_copy(ap2, ap);
  n = __crtl_vformat(0, 0, fmt, ap);
  if (n < 0) { va_end(ap2); *strp = 0; return -1; }

  buf = (char *)malloc((size_t)n + 1);
  if (!buf) { va_end(ap2); *strp = 0; return -1; }

  __crtl_vformat(buf, (size_t)n + 1, fmt, ap2);
  va_end(ap2);
  *strp = buf;
  return n;
}

int asprintf(char **strp, const char *fmt, ...) {
  va_list ap; int r;
  va_start(ap, fmt);
  r = vasprintf(strp, fmt, ap);
  va_end(ap);
  return r;
}

/* ---- stream output (rides __pxx_write) ------------------------------------ */

/* Write all n bytes of a stream to its fd. A failed write sets the stream's
   error flag and errno and returns -1, and a short write is continued. The
   std streams are unbuffered, so for them this is where an error has to be
   seen (a buffered stream's surfaces at its flush): printf
   to a full disk returned the byte count with ferror() clear, and GNU make's
   close_stdout (`make -v > /dev/full`) could not report the write error.
   bug-c-crtl-printf-reports-success-when-the-write-fails */
static long __crtl_fdwrite_raw(FILE *f, const void *p, unsigned long n) {
  const char *q = (const char *)p;
  unsigned long left = n;
  while (left) {
    long r = __pxx_write(f->fd, q, left);
    if (r < 0) {
      if (r == -EINTR) continue;
      f->err = 1;
      errno = (int)-r;
      return -1;
    }
    if (r == 0) { f->err = 1; errno = EIO; return -1; }
    q += r;
    left -= (unsigned long)r;
  }
  return (long)n;
}

/* Write out what a write-buffered stream holds. 0, or -1 with the error flag
   and errno set; the buffer is emptied either way, as glibc drops what it
   could not write. */
static int __crtl_wflush(FILE *f) {
  int n = f->wlen;
  if (n <= 0) return 0;
  f->wlen = 0;
  return __crtl_fdwrite_raw(f, f->wbuf, (unsigned long)n) < 0 ? -1 : 0;
}

/* At exit: write out every buffered stream, then stop buffering, so that an
   atexit handler that runs after this one and writes a stream still gets its
   bytes to the file. Registered on the first buffered write. */
static int __crtl_wexit_armed;
static void __crtl_wflush_all(int andStop) {
  int i;
  for (i = 0; i < 16; i++)
    if (__crtl_files[i].heap && __crtl_files[i].wbuffered) {
      __crtl_wflush(&__crtl_files[i]);
      if (andStop) __crtl_files[i].wbuffered = 0;
    }
}
static void __crtl_wexit(void) { __crtl_wflush_all(1); }

static long __crtl_fdwrite(FILE *f, const void *p, unsigned long n) {
  if (!f->wbuffered) return __crtl_fdwrite_raw(f, p, n);
  if (!f->wbuf) {
    f->wbuf = (unsigned char *)__pxx_malloc(PXX_WBUF_SIZE);
    if (!f->wbuf) { f->wbuffered = 0; return __crtl_fdwrite_raw(f, p, n); }
    if (!__crtl_wexit_armed) { __crtl_wexit_armed = 1; atexit(__crtl_wexit); }
  }
  if ((unsigned long)f->wlen + n > PXX_WBUF_SIZE) {
    if (__crtl_wflush(f) < 0) return -1;
    if (n >= PXX_WBUF_SIZE) return __crtl_fdwrite_raw(f, p, n);
  }
  memcpy(f->wbuf + f->wlen, p, n);
  f->wlen += (int)n;
  /* line buffered (setvbuf _IOLBF, setlinebuf): everything up to the LAST
     newline is written; what follows it stays pending, as under glibc. */
  if (f->wbuffered == 2) {
    int k = f->wlen;
    while (k > 0 && f->wbuf[k - 1] != '\n') k--;
    if (k > 0) {
      int rest = f->wlen - k;
      if (__crtl_fdwrite_raw(f, f->wbuf, (unsigned long)k) < 0) { f->wlen = 0; return -1; }
      if (rest) memmove(f->wbuf, f->wbuf + k, (size_t)rest);
      f->wlen = rest;
    }
  }
  return (long)n;
}

/* Every FILE write goes here: a memory stream appends to its buffer, any
   other stream writes its fd. Returns the bytes taken, or -1. */
static long __crtl_swrite(FILE *f, const void *p, unsigned long n) {
  if (f->fmem) {
    /* a NUL goes after the contents unless the data brings its own */
    int addnul = n == 0 || ((const char *)p)[n - 1] != 0;
    unsigned long k = n;
    if ((size_t)f->rpos + n > f->mcap) {
      if ((size_t)f->rpos + (size_t)addnul >= f->mcap) { f->err = 1; errno = ENOSPC; return -1; }
      k = (unsigned long)(f->mcap - (size_t)f->rpos - (size_t)addnul);
    }
    memcpy(f->rbuf + f->rpos, p, k);
    f->rpos += (int)k;
    if (f->rpos > f->rlen) {
      f->rlen = f->rpos;
      if (addnul && (size_t)f->rlen < f->mcap) f->rbuf[f->rlen] = 0;
    }
    if (k < n) { f->err = 1; errno = ENOSPC; }
    return (long)k;
  }
  if (f->mem) {
    /* at the position: over earlier bytes after a seek back, past them
       (and the zeros of a seek beyond the end) otherwise */
    if (__crtl_mgrow(f, f->mpos + n + 1) < 0) return -1;
    memcpy(f->mbuf + f->mpos, p, n);
    f->mpos += n;
    *f->mbufp = f->mbuf;
    *f->msizep = f->mpos;
    return (long)n;
  }
  return __crtl_fdwrite(f, p, n);
}

/* Render into a fixed stack buffer then push to the fd in one write; a line
   that does not fit re-renders into a heap buffer sized from the returned
   need (tcc dumps multi-KB preprocessed buffers through one printf). */
static int __crtl_vfdprintf(FILE *f, const char *fmt, va_list ap) {
  char buf[1024];
  va_list ap2;
  int n;
  va_copy(ap2, ap);
  n = __crtl_vformat(buf, sizeof(buf), fmt, ap2);
  va_end(ap2);
  if (n <= (int)sizeof(buf) - 1) {
    if (__crtl_fdwrite(f, buf, (unsigned long)n) < 0) return -1;
  } else {
    char *p = (char *)__pxx_malloc((long)n + 1);
    if (!p) { f->err = 1; errno = ENOMEM; return -1; }
    __crtl_vformat(p, (size_t)n + 1, fmt, ap);
    if (__crtl_fdwrite(f, p, (unsigned long)n) < 0) n = -1;
    __pxx_free(p);
  }
  return n;
}

/* a memory stream renders, then appends; any other stream as before */
static int __crtl_vmemprintf(FILE *stream, const char *fmt, va_list ap) {
  char buf[1024];
  va_list ap2;
  int n;
  va_copy(ap2, ap);
  n = __crtl_vformat(buf, sizeof(buf), fmt, ap2);
  va_end(ap2);
  if (n <= (int)sizeof(buf) - 1) {
    if (__crtl_swrite(stream, buf, (unsigned long)n) < 0) return -1;
  } else {
    char *p = (char *)__pxx_malloc((long)n + 1);
    if (!p) { stream->err = 1; return -1; }
    __crtl_vformat(p, (size_t)n + 1, fmt, ap);
    if (__crtl_swrite(stream, p, (unsigned long)n) < 0) n = -1;
    __pxx_free(p);
  }
  return n;
}

int vfprintf(FILE *stream, const char *fmt, va_list ap) {
  if (stream->mem || stream->fmem) return __crtl_vmemprintf(stream, fmt, ap);
  if (stream->rlen) __crtl_rdrop(stream);
  return __crtl_vfdprintf(stream, fmt, ap);
}

int vprintf(const char *fmt, va_list ap) {
  return __crtl_vfdprintf(stdout, fmt, ap);
}

int fprintf(FILE *stream, const char *fmt, ...) {
  va_list ap; int r;
  va_start(ap, fmt);
  r = vfprintf(stream, fmt, ap);
  va_end(ap);
  return r;
}

int printf(const char *fmt, ...) {
  va_list ap; int r;
  va_start(ap, fmt);
  r = __crtl_vfdprintf(stdout, fmt, ap);
  va_end(ap);
  return r;
}

/* ---- byte / string stream API (what lua's lua_writestring etc. call) ------ */

size_t fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream) {
  unsigned long total = (unsigned long)size * (unsigned long)nmemb;
  long w;
  if (total == 0) return 0;
  if (stream->rlen) __crtl_rdrop(stream);
  w = __crtl_swrite(stream, ptr, total);
  if (w <= 0) { stream->err = 1; return 0; }
  if (size == 0) return 0;
  return (size_t)((unsigned long)w / (unsigned long)size);
}

int fputs(const char *s, FILE *stream) {
  unsigned long n = 0;
  while (s[n]) n++;
  if (stream->rlen) __crtl_rdrop(stream);
  if (__crtl_swrite(stream, s, n) < 0) { stream->err = 1; return -1; }
  return (int)n;
}

int puts(const char *s) {
  unsigned long n = 0;
  while (s[n]) n++;
  if (__crtl_fdwrite(stdout, s, n) < 0) return -1;
  if (__crtl_fdwrite(stdout, "\n", 1) < 0) return -1;
  return (int)n + 1;
}

int fputc(int c, FILE *stream) {
  char ch = (char)c;
  if (stream->rlen) __crtl_rdrop(stream);
  if (__crtl_swrite(stream, &ch, 1) < 0) { stream->err = 1; return -1; }
  return c & 0xFF;
}

int putc(int c, FILE *stream) { return fputc(c, stream); }

int putchar(int c) {
  char ch = (char)c;
  if (__crtl_fdwrite(stdout, &ch, 1) < 0) return -1;
  return c & 0xFF;
}

/* ---- input (rides __pxx_read) --------------------------------------------- */

size_t fread(void *ptr, size_t size, size_t nmemb, FILE *stream) {
  unsigned long total = (unsigned long)size * (unsigned long)nmemb;
  unsigned long got = 0;
  long r;
  if (total == 0) return 0;
  while (stream->ungetn > 0 && got < total) {   /* drain the pushback first */
    ((unsigned char *)ptr)[got] = stream->ungetbuf[--stream->ungetn];
    got++;
  }
  if (got == total) { if (size == 0) return 0; return (size_t)(got / (unsigned long)size); }
  if (stream->fd == 0 && !(stream->rbuffered && stream->rpos < stream->rlen)) {
    int t;   /* Pascal's held stdin bytes are older than anything on fd 0 */
    while (got < total && (t = __pxx_stdin_take()) >= 0)
      ((unsigned char *)ptr)[got++] = (unsigned char)t;
    if (got == total) { if (size == 0) return 0; return (size_t)(got / (unsigned long)size); }
  }
  /* Buffered stream: hand out what is buffered, then read a large remainder
     straight into the caller's memory and a small one through the buffer. */
  if (stream->rbuffered) {
    while (got < total) {
      unsigned long avail = (unsigned long)(stream->rlen - stream->rpos), k;
      if (avail == 0) {
        if (total - got >= PXX_RBUF_SIZE && !stream->fmem) break;   /* the direct loop below */
        r = __crtl_rfill(stream);
        if (r == -2) break;                        /* no memory: unbuffered */
        if (r <= 0) { if (size == 0) return 0; return (size_t)(got / (unsigned long)size); }
        avail = (unsigned long)r;
      }
      k = total - got < avail ? total - got : avail;
      memcpy((unsigned char *)ptr + got, stream->rbuf + stream->rpos, k);
      stream->rpos += (int)k;
      got += k;
    }
  }
  /* LOOP until the request is satisfied or the source is exhausted. A single
     read() call is not fread: a short read is normal on a pipe, socket or tty
     and returning early there hands the caller fewer elements than were
     available, with no error to distinguish it from real EOF. And a short read
     that DID hit end-of-file must set the EOF indicator — without it a
     `while (!feof(f))` loop over a file read in one gulp never terminated on
     the flag it was written to test. gcc-oracle divergence, first run of
     tools/gcc_diff_probe.sh. */
  if (stream->wlen && __crtl_wflush(stream) < 0) return got / (size ? size : 1);
  while (got < total) {
    r = __pxx_read(stream->fd, (unsigned char *)ptr + got, total - got);
    if (r < 0) { stream->err = 1; break; }
    if (r == 0) { stream->eof = 1; break; }
    got += (unsigned long)r;
  }
  if (size == 0) return 0;
  return (size_t)(got / (unsigned long)size);
}

int fgetc(FILE *stream) {
  unsigned char ch;
  long r;
  if (stream->ungetn > 0)             /* pending pushback (see ungetc) */
    return (int)stream->ungetbuf[--stream->ungetn];
  if (stream->rbuffered && stream->rpos < stream->rlen)
    return (int)stream->rbuf[stream->rpos++];
  if (stream->fd == 0) {              /* a byte Pascal's Eof/Read peeked */
    int t = __pxx_stdin_take();
    if (t >= 0) return t;
  }
  if (stream->rbuffered) {
    r = __crtl_rfill(stream);
    if (r > 0) return (int)stream->rbuf[stream->rpos++];
    if (r != -2) return -1;           /* eof or err already set */
  }
  if (stream->wlen && __crtl_wflush(stream) < 0) return -1;
  r = __pxx_read(stream->fd, &ch, 1);
  if (r <= 0) { stream->eof = 1; return -1; }
  return (int)ch;
}

/* Push one char back so the next fgetc returns it. C guarantees one level;
   this keeps a small stack (see PXX_UNGET_MAX) because vfscanf needs to unread
   a short lookahead. EOF is a no-op and a full stack returns -1 without
   pushing -- which is the only way a caller can be told, so it must not
   silently drop the character instead. lua's chunk loader uses getc/ungetc to
   peek/skip a leading '#!' or BOM. */
int ungetc(int c, FILE *stream) {
  if (c < 0 || !stream) return -1;
  if (stream->ungetn >= PXX_UNGET_MAX) return -1;
  /* stdin: in front of Pascal's pending bytes, where ReadLn sees it too. Only
     while nothing of crtl's own is ahead of it (pushback or buffered bytes):
     else the order would break, and c stays on the stack. */
  if (stream->fd == 0 && stream->ungetn == 0 &&
      !(stream->rbuffered && stream->rpos < stream->rlen) &&
      __pxx_stdin_unget(c)) {
    stream->eof = 0;
    return (unsigned char)c;
  }
  stream->ungetbuf[stream->ungetn++] = (unsigned char)c;
  stream->eof = 0;
  return (unsigned char)c;
}

int getc(FILE *stream) { return fgetc(stream); }

int getchar(void) { return fgetc(&__crtl_stdin); }

/* Reads through fgetc, NOT through __pxx_read: reading the fd directly skipped
   any pending ungetc pushback, so `ungetc(c, f); fgets(buf, n, f)' dropped c
   and returned a line missing its first character -- no error, just a shorter
   line. vfscanf below unreads its lookahead, which makes that mix ordinary. */
char *fgets(char *s, int n, FILE *stream) {
  int i = 0;
  if (n <= 0) return 0;
  while (i < n - 1) {
    int c = fgetc(stream);
    if (c < 0) break;               /* fgetc set eof/err */
    s[i++] = (char)c;
    if (c == '\n') break;
  }
  if (i == 0) return 0;
  s[i] = 0;
  return s;
}

/* ---- file open / positioning --------------------------------------------- */

#define CRTL_O_RDONLY 0
#define CRTL_O_WRONLY 1
#define CRTL_O_RDWR   2
#define CRTL_O_CREAT  64
#define CRTL_O_TRUNC  512
#define CRTL_O_APPEND 1024

static int __crtl_mode_flags(const char *mode, int *flags) {
  int plus = 0;
  const char *p;
  if (!mode || !mode[0]) return -1;
  for (p = mode + 1; *p; p++) if (*p == '+') plus = 1;
  if (mode[0] == 'r') {
    *flags = plus ? CRTL_O_RDWR : CRTL_O_RDONLY;
    return 0;
  }
  if (mode[0] == 'w') {
    *flags = (plus ? CRTL_O_RDWR : CRTL_O_WRONLY) | CRTL_O_CREAT | CRTL_O_TRUNC;
    return 0;
  }
  if (mode[0] == 'a') {
    *flags = (plus ? CRTL_O_RDWR : CRTL_O_WRONLY) | CRTL_O_CREAT | CRTL_O_APPEND;
    return 0;
  }
  return -1;
}

FILE *fopen(const char *path, const char *mode) {
  int flags, fd;
  FILE *f;
  if (__crtl_mode_flags(mode, &flags) < 0) { errno = EINVAL; return 0; }
  fd = __pxx_open(path, flags, 438);
  if (fd < 0) { errno = -fd; return 0; }
  f = __crtl_alloc_file();
  if (!f) { __pxx_close(fd); errno = ENOMEM; return 0; }
  f->fd = fd;
  f->err = 0;
  f->eof = 0;
  f->ungetn = 0;
  f->rbuffered = 1;
  f->rpos = 0;
  f->rlen = 0;
  f->wbuffered = fd > 2;   /* never fd 0-2: Pascal writes those itself */
  f->wlen = 0;
  return f;
}

/* fdopen: wrap an already-open descriptor; mode only validated (the fd's
   own open flags govern I/O). tcc writes its output ELF via fdopen(fd,"wb"). */
FILE *fdopen(int fd, const char *mode) {
  int flags;
  FILE *f;
  if (fd < 0 || __crtl_mode_flags(mode, &flags) < 0) { errno = EINVAL; return 0; }
  f = __crtl_alloc_file();
  if (!f) { errno = ENOMEM; return 0; }
  f->fd = fd;
  f->err = 0;
  f->eof = 0;
  f->ungetn = 0;
  f->rbuffered = 1;
  f->rpos = 0;
  f->rlen = 0;
  f->wbuffered = fd > 2;   /* never fd 0-2: Pascal writes those itself */
  f->wlen = 0;
  return f;
}

int fileno(FILE *stream) {
  if (!stream) { errno = EINVAL; return -1; }
  if (stream->fd < 0) { errno = EBADF; return -1; }   /* a memory stream (glibc: EBADF) */
  return stream->fd;
}

FILE *freopen(const char *path, const char *mode, FILE *stream) {
  int flags, fd;
  if (!stream) { errno = EINVAL; return 0; }
  if (__crtl_mode_flags(mode, &flags) < 0) { errno = EINVAL; return 0; }
  __crtl_wflush(stream);   /* the old file gets what it was written */
  fd = __pxx_open(path, flags, 438);
  if (fd < 0) { errno = -fd; stream->err = 1; return 0; }
  if (stream->fd >= 0) __pxx_close(stream->fd);
  stream->wbuffered = fd > 2 && stream != stdout && stream != stderr && stream != stdin;
  stream->rpos = 0;
  stream->rlen = 0;
  stream->fd = fd;
  stream->err = 0;
  stream->eof = 0;
  stream->ungetn = 0;
  return stream;
}

int fclose(FILE *stream) {
  int rc;
  if (!stream) { errno = EINVAL; return -1; }
  if (stream->fmem) {
    if (stream->fown) __pxx_free(stream->rbuf);
    stream->fmem = 0; stream->fown = 0; stream->mcap = 0;
    stream->rbuf = 0; stream->rbuffered = 0; stream->rpos = 0; stream->rlen = 0;
    stream->err = 0; stream->eof = 0; stream->ungetn = 0;
    stream->fd = -1;
    stream->heap = 0;
    return 0;
  }
  if (stream->mem) {
    /* the contents end at the position, NUL-terminated (glibc cuts its
       buffer there); the buffer is the caller's now and the FILE goes back
       to the pool */
    stream->mbuf[stream->mpos] = 0;
    *stream->mbufp = stream->mbuf;
    *stream->msizep = stream->mpos;
    stream->mem = 0; stream->mbufp = 0; stream->msizep = 0; stream->mcap = 0;
    stream->mbuf = 0; stream->mpos = 0;
    stream->err = 0; stream->eof = 0; stream->ungetn = 0;
    stream->fd = -1;
    stream->heap = 0;
    return 0;
  }
  {
    int werr = __crtl_wflush(stream) < 0 ? errno : 0;
    rc = __pxx_close(stream->fd);
    if (werr && rc >= 0) rc = -werr;   /* a lost buffered write is fclose's error */
  }
  if (stream->wbuf) { __pxx_free(stream->wbuf); stream->wbuf = 0; }
  stream->wbuffered = 0;
  stream->wlen = 0;
  if (stream->rbuf) { __pxx_free(stream->rbuf); stream->rbuf = 0; }
  stream->rbuffered = 0;
  stream->rpos = 0;
  stream->rlen = 0;
  stream->fd = -1;
  stream->err = 0;
  stream->eof = 0;
  if (stream->heap) stream->heap = 0;
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

/* fmemopen's seek: within 0..size; SEEK_END counts from the end of the
   contents. Discards the pushback like any seek. */
static int __crtl_fmemseek(FILE *s, long long off, int whence) {
  long long base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? (long long)s->rpos - s->ungetn
                 : whence == SEEK_END ? (long long)s->rlen : -1;
  if (base < 0 || base + off < 0 || base + off > (long long)s->mcap) { errno = EINVAL; return -1; }
  s->ungetn = 0;
  s->rpos = (int)(base + off);
  s->eof = 0;
  return 0;
}

/* open_memstream's seek, as glibc's (libio strops): SEEK_END counts from the
   CURRENT POSITION, which is how glibc's write-only string stream measures
   its size, not from the furthest byte written; a position past the end is
   allowed and reads back as zeros once written past; a negative one is
   EINVAL. *msizep follows at the next write or fflush. */
static int __crtl_memseek(FILE *s, long long off, int whence) {
  long long base = whence == SEEK_SET ? 0 : whence == SEEK_CUR || whence == SEEK_END ? (long long)s->mpos : -1;
  if (base < 0 || base + off < 0) { errno = EINVAL; return -1; }
  if (__crtl_mgrow(s, (size_t)(base + off) + 1) < 0) return -1;
  s->ungetn = 0;
  s->mpos = (size_t)(base + off);
  s->eof = 0;
  return 0;
}

int fseek(FILE *stream, long off, int whence) {
  long r;
  if (!stream) { errno = EINVAL; return -1; }
  if (stream->fmem) return __crtl_fmemseek(stream, off, whence);
  if (stream->mem) return __crtl_memseek(stream, off, whence);
  /* A seek DISCARDS the pushback (C99 7.19.7.11p2) -- and a SEEK_CUR seek must
     do it before the syscall, since the fd is already past the pushed-back
     characters. Keeping them would deliver bytes from the old position after
     a seek to a new one. */
  if (__crtl_wflush(stream) < 0) return -1;
  stream->ungetn = 0;
  if (whence == SEEK_CUR) off -= (long)(stream->rlen - stream->rpos);
  stream->rpos = 0;
  stream->rlen = 0;
  r = __pxx_seek(stream->fd, off, whence);
  if (r < 0) { errno = -r; stream->err = 1; return -1; }
  stream->eof = 0;
  return 0;
}

long ftell(FILE *stream) {
  long r;
  if (!stream) { errno = EINVAL; return -1; }
  if (stream->fmem) return (long)stream->rpos - stream->ungetn;
  if (stream->mem) return (long)stream->mpos;
  r = __pxx_seek(stream->fd, 0, SEEK_CUR);
  if (r < 0) { errno = -r; stream->err = 1; return -1; }
  /* The fd has already consumed whatever is pushed back, so the POSITION A
     CALLER WILL READ FROM is that many bytes earlier. Ignoring this reports a
     spot the next fgetc will not read from -- the plausible-wrong-value shape,
     and exactly what a scanf that unreads its lookahead would leave behind. */
  return r - (long)stream->ungetn - (long)(stream->rlen - stream->rpos) + stream->wlen;
}

/* fseeko/ftello: the off_t forms. Identical to fseek/ftell here --
   __pxx_seek is already 64-bit -- but they are the ONLY spelling
   that is correct on a 32-bit target, where `long' is 32 bits and off_t is
   not, so a file past 2GB needs them. busybox's libbb/dump.c and
   util-linux/hexdump_xxd.c call them. */
int fseeko(FILE *stream, off_t off, int whence) {
  long long r;
  if (!stream) { errno = EINVAL; return -1; }
  if (stream->fmem) return __crtl_fmemseek(stream, (long long)off, whence);
  if (stream->mem) return __crtl_memseek(stream, (long long)off, whence);
  if (__crtl_wflush(stream) < 0) return -1;
  stream->ungetn = 0;                 /* as fseek: a seek discards the pushback */
  if (whence == SEEK_CUR) off -= (off_t)(stream->rlen - stream->rpos);
  stream->rpos = 0;
  stream->rlen = 0;
  r = __pxx_seek(stream->fd, (long long)off, whence);
  if (r < 0) { errno = (int)-r; stream->err = 1; return -1; }
  stream->eof = 0;
  return 0;
}

off_t ftello(FILE *stream) {
  long long r;
  if (!stream) { errno = EINVAL; return -1; }
  if (stream->fmem) return (off_t)stream->rpos - stream->ungetn;
  if (stream->mem) return (off_t)stream->mpos;
  r = __pxx_seek(stream->fd, 0, SEEK_CUR);
  if (r < 0) { errno = (int)-r; stream->err = 1; return -1; }
  return (off_t)(r - (long long)stream->ungetn - (long long)(stream->rlen - stream->rpos) + stream->wlen);   /* as ftell */
}

/* getdelim/getline (POSIX.1-2008). The buffer is grown with realloc and handed
   back through the *lineptr and *n arguments so the caller may reuse it across
   calls, and frees
   it once at the end. *lineptr may start NULL with *n zero, which is how it is
   almost always called.

   WHAT IT RETURNS IS NOT strlen. The delimiter is KEPT, the result is
   NUL-terminated, and the count is the number of bytes before that NUL -- so a
   line holding an embedded NUL still reports its true length, which is the
   whole reason this exists rather than fgets. -1 at end of file with nothing
   read, and -1 on error; feof/ferror tell those apart, as usual. */
ssize_t getdelim(char **lineptr, size_t *n, int delim, FILE *stream) {
  size_t len = 0;
  int c;

  if (!lineptr || !n || !stream) { errno = EINVAL; return -1; }
  if (!*lineptr || *n < 2) {
    char *p = (char *)realloc(*lineptr, 128);
    if (!p) { errno = ENOMEM; return -1; }
    *lineptr = p;
    *n = 128;
  }
  for (;;) {
    c = fgetc(stream);
    if (c < 0) break;
    /* Room for this byte AND the terminator, always -- the +2 is the whole
       invariant, and an off-by-one here writes the NUL one past the buffer. */
    if (len + 2 > *n) {
      size_t cap = *n * 2;
      char *p = (char *)realloc(*lineptr, cap);
      if (!p) { errno = ENOMEM; return -1; }
      *lineptr = p;
      *n = cap;
    }
    (*lineptr)[len++] = (char)c;
    if (c == delim) break;
  }
  if (len == 0) return -1;          /* end of file (or error) with nothing read */
  (*lineptr)[len] = '\0';
  return (ssize_t)len;
}

ssize_t getline(char **lineptr, size_t *n, FILE *stream) {
  return getdelim(lineptr, n, '\n', stream);
}

void rewind(FILE *stream) {
  if (stream && stream->fmem) { __crtl_fmemseek(stream, 0, SEEK_SET); stream->err = 0; return; }
  if (stream && stream->mem) { __crtl_memseek(stream, 0, SEEK_SET); stream->err = 0; return; }
  if (stream) {
    __crtl_wflush(stream);
    stream->ungetn = 0;
    stream->rpos = 0;
    stream->rlen = 0;
    if (__pxx_seek(stream->fd, 0, SEEK_SET) < 0) stream->err = 1;
    else stream->eof = 0;
  }
}

/* tmpfile(3): an anonymous read/write stream, gone when it is closed. Was a
   stub that refused (EINVAL), so a caller that did not check dereferenced
   NULL. Made in /tmp as glibc does (it does not consult TMPDIR here), and
   unlinked at once, so nothing is left behind even if the program dies. */
FILE *tmpfile(void) {
  char name[] = "/tmp/tmpfXXXXXX";
  FILE *f;
  int fd = mkstemp(name);
  if (fd < 0) return 0;
  unlink(name);
  f = fdopen(fd, "w+");
  if (!f) { int e = errno; close(fd); errno = e; }
  return f;
}
char *tmpnam(char *s) { (void)s; errno = EINVAL; return 0; }
int remove(const char *path) { int rc = __pxx_remove(path); if (rc < 0) { errno = -rc; return -1; } return 0; }
int rename(const char *oldp, const char *newp) { int rc = __pxx_rename(oldp, newp); if (rc < 0) { errno = -rc; return -1; } return 0; }

/* read/write/close/lseek/pread/pwrite used to live here, which meant they were
   reachable only by including <stdio.h> — a program that included just
   <unistd.h> (where they are DECLARED) got a glibc import instead and stopped
   being statically linked. They now live in src/unistd.c, and the include below
   keeps this path working. */

/* ---- buffering / status --------------------------------------------------- */

int fflush(FILE *stream) {
  /* A write-buffered stream writes out what it holds (NULL: every one). A READ-buffered
     stream gives its unread bytes back to the fd, as glibc does for a
     seekable input file: after fflush the descriptor's position is the
     stream's, which is what a caller that then reads the fd directly or
     forks a child onto it expects. */
  if (stream && stream->mem) { *stream->mbufp = stream->mbuf; *stream->msizep = stream->mpos; return 0; }
  if (!stream) { __crtl_wflush_all(0); return 0; }   /* every buffered stream */
  if (stream->wlen && __crtl_wflush(stream) < 0) return -1;
  if (stream->rlen) __crtl_rdrop(stream);
  return 0;
}
int feof(FILE *stream) { return stream->eof; }
int ferror(FILE *stream) { return stream->err; }
void clearerr(FILE *stream) { stream->err = 0; stream->eof = 0; }
/* setvbuf answers HONESTLY. _IONBF is always met (a buffered stream is
   flushed and stops buffering), and a
   request for _IOFBF or _IOLBF cannot be met and FAILS (nonzero; C99 7.19.5.6
   lets setvbuf fail). It used to return 0 for everything, which told a caller
   that checks the result that its buffer and mode had been adopted when nothing
   had happened: a silent wrong answer. The caller's buffer is never retained.
   Real buffering is feature-c-crtl-stdio-buffering-and-setvbuf. */
/* _IOFBF and _IOLBF are honoured on the streams that CAN buffer -- the ones
   fopen/fdopen/popen made on a descriptor above 2 -- and refused (-1) on
   stdin/stdout/stderr, descriptors 0-2 and memory streams, which still write
   through because Pascal's writeln writes fd 1 and 2 itself (the ordering
   problem in feature-b-buffered-text-io-and-settextbuf). A caller's buffer and
   size are not used: C lets an implementation keep its own ("may be used"),
   and every buffered stream here already has PXX_WBUF_SIZE bytes.
   feature-c-crtl-stdio-buffering-and-setvbuf */
int setvbuf(FILE *stream, char *buf, int mode, size_t size)
{
    (void)buf; (void)size;
    if (!stream) return -1;
    if (mode == _IONBF) {
        if (stream->rlen) __crtl_rdrop(stream);
        stream->rbuffered = 0;   /* reads go straight to the fd again */
        __crtl_wflush(stream);
        stream->wbuffered = 0;   /* and writes */
        return 0;
    }
    if (mode != _IOFBF && mode != _IOLBF) return -1;   /* invalid mode */
    if (!stream->heap || stream->fmem || stream->fd <= 2 ||
        stream == stdin || stream == stdout || stream == stderr)
        return -1;   /* writes through; see above */
    if (__crtl_wflush(stream) < 0) return -1;
    stream->rbuffered = 1;
    stream->wbuffered = mode == _IOLBF ? 2 : 1;
    return 0;
}
/* setbuf(s, NULL) is setvbuf(s, NULL, _IONBF, 0) and setbuf(s, buf) is
   _IOFBF (C11 7.21.5.5). setbuf returns nothing, so a refused _IOFBF on a
   stream that writes through stays as it is. */
void setbuf(FILE *stream, char *buf) {
    if (!stream) return;
    (void)setvbuf(stream, buf, buf ? _IOFBF : _IONBF, BUFSIZ);
}
/* BSD's line-buffering request. Returns nothing; on a stream that writes
   straight through it changes nothing, and that stream already delivers every
   line at least as early as line buffering would. */
void setlinebuf(FILE *stream) {
    if (stream) (void)setvbuf(stream, NULL, _IOLBF, 0);
}

/* ---- the _unlocked family ------------------------------------------------- */

/* These are ALIASES, not stubs. glibc's _unlocked spellings differ from the
   plain ones only by skipping the per-FILE lock, and crtl's FILE has no lock
   to skip — so each of these already has the full semantics of the name it
   forwards to, on a single-threaded stream. Nothing is weakened.

   They are here because real code reaches for them for speed and expects the
   declaration from <stdio.h>: busybox's libbb uses fputs_unlocked /
   putchar_unlocked / ferror_unlocked / fileno_unlocked throughout, and a
   caller that cannot find them falls back to nothing at all. */
int    fileno_unlocked(FILE *stream)  { return fileno(stream); }
int    ferror_unlocked(FILE *stream)  { return ferror(stream); }
int    feof_unlocked(FILE *stream)    { return feof(stream); }
void   clearerr_unlocked(FILE *stream){ clearerr(stream); }
int    fflush_unlocked(FILE *stream)  { return fflush(stream); }
int    fputs_unlocked(const char *s, FILE *stream) { return fputs(s, stream); }
int    fputc_unlocked(int c, FILE *stream)  { return fputc(c, stream); }
int    putc_unlocked(int c, FILE *stream)   { return fputc(c, stream); }
int    putchar_unlocked(int c)              { return putchar(c); }
int    fgetc_unlocked(FILE *stream)         { return fgetc(stream); }
int    getc_unlocked(FILE *stream)          { return fgetc(stream); }
int    getchar_unlocked(void)               { return getchar(); }
char  *fgets_unlocked(char *s, int n, FILE *stream) { return fgets(s, n, stream); }
size_t fread_unlocked(void *ptr, size_t size, size_t nmemb, FILE *stream)
       { return fread(ptr, size, nmemb, stream); }
size_t fwrite_unlocked(const void *ptr, size_t size, size_t nmemb, FILE *stream)
       { return fwrite(ptr, size, nmemb, stream); }

/* The lock operations themselves, for the same reason: single-threaded streams
   make them no-ops with correct semantics, and ftrylockfile succeeding (0) is
   the truthful answer when there is no contention possible. */
void flockfile(FILE *stream)    { (void)stream; }
void funlockfile(FILE *stream)  { (void)stream; }
int  ftrylockfile(FILE *stream) { (void)stream; return 0; }

/* ---- minimal sscanf ------------------------------------------------------- */
/* Enough for cJSON's number-roundtrip check (`sscanf(buf, "%lg", &d)`) plus the
   common integer/string conversions, so a real C library that scans strings can
   build and run libc-free. Supported: leading-whitespace skipping, literal
   character match, and the conversions %d/%i/%u/%x/%o (with l/ll length →
   long/long long), %f/%e/%g (with l/L length → double, else float), %s
   (whitespace-delimited, NUL-terminated), %c (single char), and %%. Field width
   and the '*' assignment-suppression flag are NOT supported (cJSON uses neither).
   Numeric conversions delegate to strtol/strtod for correctness. Returns the
   number of input items successfully assigned (C sscanf semantics). */
int vsscanf(const char *s, const char *fmt, va_list ap) {
  int count = 0;
  const char *p = fmt;
  const char *s0 = s;
  while (*p) {
    if (isspace((unsigned char)*p)) {
      while (isspace((unsigned char)*s)) s++;
      p++;
      continue;
    }
    if (*p != '%') {
      if (*s != *p) break;
      s++; p++;
      continue;
    }
    p++; /* past '%' */
    {
      int lng = 0, shrt = 0, suppress = 0, width = -1, ldbl = 0;
      char conv;
      /* '*' suppresses assignment: the field is CONSUMED but no argument is
         taken and it does not count towards the return value. */
      if (*p == '*') { suppress = 1; p++; }
      /* Field WIDTH. Its absence used to fall through to the
         unsupported-conversion break below, so `%15s` -- the safe spelling
         everyone is told to use -- silently abandoned the whole scan and
         returned a short count with the destination untouched. */
      if (*p >= '0' && *p <= '9') {
        width = 0;
        while (*p >= '0' && *p <= '9') { width = width * 10 + (*p - '0'); p++; }
      }
      while (*p == 'l' || *p == 'L' || *p == 'h') {
        if (*p == 'l' || *p == 'L') lng++; else shrt++;
        if (*p == 'L') ldbl = 1;
        p++;
      }
      conv = *p;
      if (conv == 'X') conv = 'x';   /* the same conversion (C11 7.21.6.2) */
      if (conv == '\0') break;
      p++;
      /* Leading whitespace is skipped before every conversion EXCEPT %c, %[ and
         %n — those three read (or measure) the input exactly where it stands.
         C99 7.19.6.2p5/p8. */
      if (conv != 'c' && conv != '%' && conv != '[' && conv != 'n')
        while (isspace((unsigned char)*s)) s++;
      if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'x' || conv == 'o') {
        char wbuf[64];
        const char *nsrc = s;
        char *end;
        long long v;
        /* %i takes its base from the number, as strtol's base 0 does: 0x86 is
           134, 010 is 8. It was read as decimal, so `0x86` gave 0 and the
           rest of the field was left unread; xkbcomp scans every number of a
           keymap with "%i" and turned Xorg's Private(type=0x86) actions into
           NoAction. vfscanf below already had the prefixes.
           bug-crtl-sscanf-percent-i-reads-hex-and-octal-as-decimal */
        int base = (conv == 'x') ? 16 : (conv == 'o') ? 8 : (conv == 'i') ? 0 : 10;
        /* A width limits how many characters the conversion may look at, so
           the number is parsed out of a bounded copy rather than the tail. */
        if (width >= 0) {
          int w = width; int j = 0;
          if (w > (int)sizeof(wbuf) - 1) w = (int)sizeof(wbuf) - 1;
          while (j < w && s[j]) { wbuf[j] = s[j]; j++; }
          wbuf[j] = '\0';
          nsrc = wbuf;
        }
        v = strtoll(nsrc, &end, base);
        if (end == nsrc) break;
        s += (end - nsrc);              /* advance by what was actually eaten */
        if (!suppress) {
          if (lng >= 2) *va_arg(ap, long long *) = v;
          else if (lng == 1) *va_arg(ap, long *) = (long)v;
          else if (shrt >= 2) *va_arg(ap, signed char *) = (signed char)v;
          else if (shrt == 1) *va_arg(ap, short *) = (short)v;
          else *va_arg(ap, int *) = (int)v;
          count++;
        }
      } else if (conv == 'f' || conv == 'e' || conv == 'g' ||
                 conv == 'F' || conv == 'E' || conv == 'G') {
        char wbuf[128];
        const char *nsrc = s;
        char *end;
        double v = 0;
        long double lv = 0;
        if (width >= 0) {
          int w = width; int j = 0;
          if (w > (int)sizeof(wbuf) - 1) w = (int)sizeof(wbuf) - 1;
          while (j < w && s[j]) { wbuf[j] = s[j]; j++; }
          wbuf[j] = '\0';
          nsrc = wbuf;
        }
        if (ldbl) lv = strtold(nsrc, &end); else v = lng >= 1 ? strtod(nsrc, &end) : strtof(nsrc, &end);
        if (end == nsrc) break;
        s += (end - nsrc);
        if (!suppress) {
          if (ldbl) *va_arg(ap, long double *) = lv;
          else if (lng >= 1) *va_arg(ap, double *) = v;
          else *va_arg(ap, float *) = (float)v;
          count++;
        }
      } else if (conv == 's') {
        char *dst = suppress ? 0 : va_arg(ap, char *);
        int taken = 0;
        if (*s == '\0') break;
        while (*s && !isspace((unsigned char)*s) &&
               (width < 0 || taken < width)) {
          if (dst) *dst++ = *s;
          s++; taken++;
        }
        if (dst) *dst = '\0';
        if (!suppress) count++;
      } else if (conv == 'c') {
        /* %c with a width reads exactly that many characters and does NOT
           terminate them -- the default is one. */
        char *dst = suppress ? 0 : va_arg(ap, char *);
        int want = (width < 0) ? 1 : width;
        int taken = 0;
        if (*s == '\0') break;
        while (*s && taken < want) {
          if (dst) *dst++ = *s;
          s++; taken++;
        }
        if (taken < want) break;        /* an incomplete %c field fails */
        if (!suppress) count++;
      } else if (conv == '[') {
        /* SCANSET. Was an unsupported conversion, so `%[^,]` -- the ordinary way
           to read a delimited field -- silently abandoned the whole scan and
           returned a short count with the destination untouched.
           `p` already points at the first character of the set (past the '['). */
        unsigned char set[256];
        int neg = 0, i, taken = 0;
        char *dst;
        for (i = 0; i < 256; i++) set[i] = 0;
        if (*p == '^') { neg = 1; p++; }
        /* A ']' FIRST in the set is a literal ']', not the terminator. */
        if (*p == ']') { set[(unsigned char)']'] = 1; p++; }
        while (*p && *p != ']') {
          if (p[1] == '-' && p[2] && p[2] != ']') {
            unsigned char lo = (unsigned char)p[0], hi = (unsigned char)p[2];
            if (lo <= hi) { for (i = lo; i <= hi; i++) set[i] = 1; }
            else { set[lo] = 1; set[(unsigned char)'-'] = 1; set[hi] = 1; }
            p += 3;
          } else {
            set[(unsigned char)*p] = 1;
            p++;
          }
        }
        if (*p == ']') p++;             /* past the closing bracket */
        dst = suppress ? 0 : va_arg(ap, char *);
        while (*s && (width < 0 || taken < width) &&
               (neg ? !set[(unsigned char)*s] : set[(unsigned char)*s])) {
          if (dst) *dst++ = *s;
          s++; taken++;
        }
        /* C99 7.19.6.2p12: %[ requires at least one matching character. */
        if (taken == 0) break;
        if (dst) *dst = '\0';
        if (!suppress) count++;
      } else if (conv == 'n') {
        /* Characters consumed SO FAR. Was unsupported, so the caller's counter
           kept whatever it held -- usually uninitialised -- and nothing said so.
           %n takes an argument but does NOT count toward the return value
           (C99 7.19.6.2p12), which is why the return looked right. */
        if (!suppress) {
          if (lng >= 2) *va_arg(ap, long long *) = (long long)(s - s0);
          else if (lng == 1) *va_arg(ap, long *) = (long)(s - s0);
          else if (shrt >= 2) *va_arg(ap, signed char *) = (signed char)(s - s0);
          else if (shrt == 1) *va_arg(ap, short *) = (short)(s - s0);
          else *va_arg(ap, int *) = (int)(s - s0);
        }
      } else if (conv == '%') {
        if (*s != '%') break;
        s++;
      } else {
        break; /* unsupported conversion: stop, matching glibc's early return */
      }
    }
  }
  /* C99 7.19.6.7p9: EOF when an INPUT failure occurs before any conversion —
     distinct from 0, which means input WAS available and simply did not match.
     Callers rely on the difference: `while (sscanf(...) != EOF)` terminates on
     the former and spins forever on the latter, and error paths use it to tell
     "no more input" from "malformed input". This returned 0 for both.

     The test is "input exhausted after leading whitespace", not "input was
     empty", because scanf skips leading whitespace before every conversion —
     glibc gives EOF for a whitespace-only string too. And it is measured from
     the START rather than from wherever the scan stopped, because
     sscanf("abc", "abc") consumed its input successfully and must return 0,
     not EOF, even though it ends at the terminator with nothing assigned. */
  if (count == 0 && *fmt != 0) {
    const char *q = s0;
    while (isspace((unsigned char)*q)) q++;
    if (*q == 0) return EOF;
  }
  return count;
}

int sscanf(const char *s, const char *fmt, ...) {
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vsscanf(s, fmt, ap);
  va_end(ap);
  return r;
}


/* ---- fscanf: the same conversions, read from a STREAM ---------------------
 *
 * NOT vsscanf on a buffered line. That is the obvious spelling and it is wrong:
 * scanf must leave the stream positioned exactly after the last character a
 * conversion consumed, and a reader that slurps a line first has already eaten
 * the rest of it. busybox's debianutils/start_stop_daemon.c reads a pidfile
 * with `fscanf(f, "%u", &pid)' and then nothing else, so the over-read would
 * not show there -- which is exactly why it must not be written that way.
 *
 * So this is character-driven: every conversion reads while the input can
 * still belong to it and unreads the one character that ended it. Some need a
 * SHORT lookahead rather than one character -- `0x' with no hex digit behind
 * it, a lone `-', a float whose exponent never arrived -- and that is what the
 * pushback stack at the top of this file is for. The deepest case is three
 * (sign, `0', `x'), well inside PXX_UNGET_MAX.
 *
 * Supported set matches vsscanf: whitespace skipping, literal match, '*'
 * suppression, field width, l/ll/h/hh lengths, %d %i %u %x %o %f %e %g %s %c
 * %[ %n %%. Numeric conversions delegate to strtoll/strtod, so the value is
 * the same one sscanf would have produced from the same characters.
 */

/* One character, counting what has been consumed so far (%n reads this). */
static int sc_get(FILE *fp, int *nread) {
  int c = fgetc(fp);
  if (c >= 0) (*nread)++;
  return c;
}

/* Put one back. EOF is not pushed -- there is nothing to unread. */
static void sc_unget(int c, FILE *fp, int *nread) {
  if (c < 0) return;
  ungetc(c, fp);
  (*nread)--;
}

static int sc_digit_ok(int c, int base) {
  if (c < 0) return 0;
  if (base == 8)  return c >= '0' && c <= '7';
  if (base == 10) return c >= '0' && c <= '9';
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

int vfscanf(FILE *fp, const char *fmt, va_list ap) {
  int count = 0, nread = 0, c;
  const char *p = fmt;

  if (!fp || !fmt) return EOF;

  while (*p) {
    if (isspace((unsigned char)*p)) {
      /* A whitespace directive matches ANY run of whitespace, including none,
         and end of file ends it without being a failure. */
      do { c = sc_get(fp, &nread); } while (c >= 0 && isspace(c));
      sc_unget(c, fp, &nread);
      p++;
      continue;
    }
    if (*p != '%') {
      c = sc_get(fp, &nread);
      if (c != (unsigned char)*p) { sc_unget(c, fp, &nread); goto done; }
      p++;
      continue;
    }
    p++;                                          /* past '%' */
    {
      int lng = 0, shrt = 0, suppress = 0, width = -1, ldbl = 0;
      char conv;
      if (*p == '*') { suppress = 1; p++; }
      if (*p >= '0' && *p <= '9') {
        width = 0;
        while (*p >= '0' && *p <= '9') { width = width * 10 + (*p - '0'); p++; }
      }
      while (*p == 'l' || *p == 'L' || *p == 'h') {
        if (*p == 'l' || *p == 'L') lng++; else shrt++;
        if (*p == 'L') ldbl = 1;
        p++;
      }
      conv = *p;
      if (conv == 'X') conv = 'x';   /* the same conversion (C11 7.21.6.2) */
      if (conv == '\0') break;
      p++;
      /* Leading whitespace is skipped before every conversion EXCEPT %c, %[
         and %n -- those read (or measure) the input where it stands.
         C99 7.19.6.2p5/p8. */
      if (conv != 'c' && conv != '%' && conv != '[' && conv != 'n') {
        do { c = sc_get(fp, &nread); } while (c >= 0 && isspace(c));
        sc_unget(c, fp, &nread);
      }

      if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'x' || conv == 'o') {
        char buf[72];
        char *end;
        long long v;
        int n = 0, base = (conv == 'x') ? 16 : (conv == 'o') ? 8 : 10;
        int ndig = 0;
        int room = (width < 0 || width > (int)sizeof(buf) - 1)
                   ? (int)sizeof(buf) - 1 : width;
        c = sc_get(fp, &nread);
        if ((c == '+' || c == '-') && n < room) { buf[n++] = (char)c; c = sc_get(fp, &nread); }
        /* %i takes its base from the prefix; %x tolerates an optional one. */
        if (c == '0' && n < room) {
          buf[n++] = (char)c; ndig++;
          c = sc_get(fp, &nread);
          if ((c == 'x' || c == 'X') && (conv == 'x' || conv == 'i') && n < room) {
            base = 16; ndig = 0;   /* the prefix is not a digit */
            buf[n++] = (char)c;
            c = sc_get(fp, &nread);
          } else if (conv == 'i') {
            base = 8;
          }
        }
        while (sc_digit_ok(c, base) && n < room) {
          buf[n++] = (char)c; ndig++;
          c = sc_get(fp, &nread);
        }
        sc_unget(c, fp, &nread);            /* the character that ended it */
        buf[n] = '\0';
        /* MATCHING FAILURE, and only the character that ended the field goes
           back -- the sign, or a `0x' with no hex digit behind it, stays
           consumed. That is glibc's behaviour and C99 7.19.6.2p9 requires no
           more ("the offending input character is left unread"). Restoring the
           whole lookahead is the tempting alternative and it is a DIFFERENT
           library: `fscanf(f, "%d", &a)' on "-x" then leaves "-x", where glibc
           leaves "x", and the next directive sees another character. Measured
           against glibc, not reasoned about. Note "0x" with no digit is a
           FAILURE here rather than a conversion of the leading 0, which is the
           same measurement. */
        if (ndig == 0) goto done;
        v = strtoll(buf, &end, (conv == 'i') ? 0 : base);
        if (end == buf) goto done;
        /* Anything strtoll did not take was never part of the field. */
        while (buf + n > end) sc_unget((unsigned char)buf[--n], fp, &nread);
        if (!suppress) {
          if (lng >= 2) *va_arg(ap, long long *) = v;
          else if (lng == 1) *va_arg(ap, long *) = (long)v;
          else if (shrt >= 2) *va_arg(ap, signed char *) = (signed char)v;
          else if (shrt == 1) *va_arg(ap, short *) = (short)v;
          else *va_arg(ap, int *) = (int)v;
          count++;
        }
      } else if (conv == 'f' || conv == 'e' || conv == 'g' ||
                 conv == 'F' || conv == 'E' || conv == 'G' || conv == 'a' || conv == 'A') {
        char buf[136];
        char *end;
        double v = 0;
        long double lv = 0;
        int n = 0, hex = 0, seen_exp = 0, seen_dot = 0, seen_dig = 0;
        int room = (width < 0 || width > (int)sizeof(buf) - 1)
                   ? (int)sizeof(buf) - 1 : width;
        c = sc_get(fp, &nread);
        if ((c == '+' || c == '-') && n < room) { buf[n++] = (char)c; c = sc_get(fp, &nread); }
        if (c == '0' && n < room) {
          buf[n++] = (char)c; seen_dig = 1;
          c = sc_get(fp, &nread);
          if ((c == 'x' || c == 'X') && n < room) {
            hex = 1; seen_dig = 0; buf[n++] = (char)c; c = sc_get(fp, &nread);
          }
        }
        /* COLLECT ONLY WHAT KEEPS THE TOKEN A VALID PREFIX of a float. That is
           C99 7.19.6.2p6's "longest initial subsequence of a matching
           sequence", and getting it right is what makes the failure test below
           sound: a token that is a valid prefix but not a valid number ("1e+",
           "0x", "-") is a MATCHING FAILURE with everything consumed, while
           "1.2.3" must stop at the second dot and convert 1.2. A looser
           collector conflates the two -- it grabs the second dot and then
           reports a matching failure for a number glibc converts. */
        while (n < room) {
          int ok = 0;
          if (c >= '0' && c <= '9') { ok = 1; seen_dig = 1; }
          else if (hex && ((c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) { ok = 1; seen_dig = 1; }
          else if (c == '.' && !seen_dot && !seen_exp) { ok = 1; seen_dot = 1; }
          else if (!hex && !seen_exp && seen_dig && (c == 'e' || c == 'E')) { ok = 1; seen_exp = 1; }
          else if (hex && !seen_exp && seen_dig && (c == 'p' || c == 'P')) { ok = 1; seen_exp = 1; }
          else if ((c == '+' || c == '-') && n > 0 &&
                   (buf[n-1] == 'e' || buf[n-1] == 'E' ||
                    buf[n-1] == 'p' || buf[n-1] == 'P')) ok = 1;
          if (!ok) break;
          buf[n++] = (char)c;
          c = sc_get(fp, &nread);
        }
        sc_unget(c, fp, &nread);
        buf[n] = '\0';
        if (ldbl) lv = strtold(buf, &end); else v = lng >= 1 ? strtod(buf, &end) : strtof(buf, &end);
        /* Every collected character was part of the item, so strtod stopping
           short means the item is not a number: a matching failure, with the
           characters left consumed, exactly as for the integers above. */
        if (end != buf + n) goto done;
        if (!suppress) {
          if (ldbl) *va_arg(ap, long double *) = lv;
          else if (lng >= 1) *va_arg(ap, double *) = v;
          else *va_arg(ap, float *) = (float)v;
          count++;
        }
      } else if (conv == 's') {
        char *dst = suppress ? 0 : va_arg(ap, char *);
        int taken = 0;
        c = sc_get(fp, &nread);
        if (c < 0) goto done;                       /* input failure */
        while (c >= 0 && !isspace(c) && (width < 0 || taken < width)) {
          if (dst) *dst++ = (char)c;
          taken++;
          c = sc_get(fp, &nread);
        }
        sc_unget(c, fp, &nread);
        if (dst) *dst = '\0';
        if (!suppress) count++;
      } else if (conv == 'c') {
        char *dst = suppress ? 0 : va_arg(ap, char *);
        int want = (width < 0) ? 1 : width;
        int taken = 0;
        while (taken < want) {
          c = sc_get(fp, &nread);
          if (c < 0) break;
          if (dst) *dst++ = (char)c;
          taken++;
        }
        if (taken < want) goto done;                /* an incomplete %c fails */
        if (!suppress) count++;
      } else if (conv == '[') {
        unsigned char set[256];
        int neg = 0, i, taken = 0;
        char *dst;
        for (i = 0; i < 256; i++) set[i] = 0;
        if (*p == '^') { neg = 1; p++; }
        if (*p == ']') { set[(unsigned char)']'] = 1; p++; }
        while (*p && *p != ']') {
          if (p[1] == '-' && p[2] && p[2] != ']') {
            unsigned char lo = (unsigned char)p[0], hi = (unsigned char)p[2];
            if (lo <= hi) { for (i = lo; i <= hi; i++) set[i] = 1; }
            else { set[lo] = 1; set[(unsigned char)'-'] = 1; set[hi] = 1; }
            p += 3;
          } else {
            set[(unsigned char)*p] = 1;
            p++;
          }
        }
        if (*p == ']') p++;
        dst = suppress ? 0 : va_arg(ap, char *);
        c = sc_get(fp, &nread);
        while (c >= 0 && (width < 0 || taken < width) &&
               (neg ? !set[(unsigned char)c] : set[(unsigned char)c])) {
          if (dst) *dst++ = (char)c;
          taken++;
          c = sc_get(fp, &nread);
        }
        sc_unget(c, fp, &nread);
        if (taken == 0) goto done;      /* C99 7.19.6.2p12: at least one */
        if (dst) *dst = '\0';
        if (!suppress) count++;
      } else if (conv == 'n') {
        /* Takes an argument but does NOT count toward the return value. */
        if (!suppress) {
          if (lng >= 2) *va_arg(ap, long long *) = (long long)nread;
          else if (lng == 1) *va_arg(ap, long *) = (long)nread;
          else if (shrt >= 2) *va_arg(ap, signed char *) = (signed char)nread;
          else if (shrt == 1) *va_arg(ap, short *) = (short)nread;
          else *va_arg(ap, int *) = nread;
        }
      } else if (conv == '%') {
        c = sc_get(fp, &nread);
        if (c != '%') { sc_unget(c, fp, &nread); goto done; }
      } else {
        goto done;   /* unsupported conversion: stop, as glibc does */
      }
    }
  }
done:
  /* EOF, not 0, when an INPUT FAILURE happened before anything was converted
     -- the difference `while (fscanf(...) != EOF)' depends on. The test is the
     EOF INDICATOR, not "nothing was read": `%d' against a stream holding only
     a newline consumes that newline while skipping leading whitespace and then
     hits end of file, and glibc calls that EOF. Counting characters instead
     returned 0 there and the loop never terminated. A format that merely
     failed to MATCH available input leaves the indicator clear and still
     returns 0, which is the distinction callers use. */
  if (count == 0 && feof(fp)) return EOF;
  return count;
}

int fscanf(FILE *fp, const char *fmt, ...) {
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfscanf(fp, fmt, ap);
  va_end(ap);
  return r;
}

int scanf(const char *fmt, ...) {
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vfscanf(stdin, fmt, ap);
  va_end(ap);
  return r;
}

int vscanf(const char *fmt, va_list ap) {
  return vfscanf(stdin, fmt, ap);
}

/* perror: "<msg>: <strerror(errno)>\n" on STDERR, and just the error text when
 * msg is NULL or empty — the exact shape callers' output is diffed against.
 * Goes to fd 2 directly rather than through stdout's buffering, so it is not
 * reordered relative to the failure it reports. */
void perror(const char *msg) {
  const char *e = strerror(errno);
  if (msg && *msg) {
    fputs(msg, stderr);
    fputs(": ", stderr);
  }
  fputs(e, stderr);
  fputs("\n", stderr);
}


/* dprintf / vdprintf: format to a DESCRIPTOR, with no FILE buffering in the way.
 *
 * A fixed buffer, and a LONG result is formatted twice rather than truncated:
 * vsnprintf reports the length it WOULD have written, so an overlong line is
 * re-formatted into a heap buffer of exactly that size. Truncating instead
 * would silently drop the tail of a trace line, which is the failure this whole
 * area keeps producing -- output that looks right and is short.
 *
 * The write is retried on a short count, because write(2) is permitted to
 * transfer fewer bytes than asked on a pipe, and a shell's trace fd usually IS
 * a pipe. Returns the number of bytes written, or -1.
 */
int vdprintf(int fd, const char *fmt, va_list ap) {
  char stackbuf[512];
  char *buf = stackbuf;
  char *heap = 0;
  int n, off, total;
  va_list ap2;

  va_copy(ap2, ap);
  n = vsnprintf(stackbuf, sizeof stackbuf, fmt, ap);
  if (n < 0) { va_end(ap2); return -1; }
  if ((size_t)n >= sizeof stackbuf) {
    heap = (char *)malloc((size_t)n + 1);
    if (!heap) { va_end(ap2); return -1; }
    n = vsnprintf(heap, (size_t)n + 1, fmt, ap2);
    if (n < 0) { free(heap); va_end(ap2); return -1; }
    buf = heap;
  }
  va_end(ap2);

  off = 0;
  total = n;
  while (off < total) {
    long w = write(fd, buf + off, (size_t)(total - off));
    if (w <= 0) { if (heap) free(heap); return -1; }
    off += (int)w;
  }
  if (heap) free(heap);
  return total;
}

int dprintf(int fd, const char *fmt, ...) {
  va_list ap;
  int r;
  va_start(ap, fmt);
  r = vdprintf(fd, fmt, ap);
  va_end(ap);
  return r;
}


/* ---- popen / pclose -------------------------------------------------------
 *
 * `/bin/sh -c command', with one pipe wired to the child's stdout ("r") or
 * stdin ("w"). busybox's editors/awk.c needs it for `cmd | getline' and
 * `print | cmd'.
 *
 * THIS RUNS A SHELL, and that is a change of position for this runtime rather
 * than a gap being filled. stdlib.c's system() has always returned -1 with the
 * note "the libc-free runtime has no command processor" -- true when it was
 * written, and no longer: crtl has fork, execvp, pipe, dup2 and waitpid now, so
 * the machinery is here and the only question left is whether a /bin/sh exists
 * on the target. When it does not, execvp fails, the child exits 127, and the
 * caller sees exactly what glibc shows it in the same situation. That is a real
 * answer; -1 for every command was not.
 *
 * The child closes ONLY the ends it must, and the parent closes its copy of the
 * child's end before returning -- a forgotten copy leaves the pipe open, so the
 * reader never sees EOF and pclose blocks forever, which is the failure this
 * shape is famous for.
 */
struct pxx_popen_slot { FILE *fp; int pid; };
static struct pxx_popen_slot pxx_popens[16];

FILE *popen(const char *command, const char *mode) {
  int fds[2], i, slot = -1, reading;
  int pid;
  FILE *fp;

  if (!command || !mode || (mode[0] != 'r' && mode[0] != 'w')) {
    errno = EINVAL; return 0;
  }
  reading = (mode[0] == 'r');

  for (i = 0; i < 16; i++) if (!pxx_popens[i].fp) { slot = i; break; }
  if (slot < 0) { errno = EMFILE; return 0; }

  if (pipe(fds) != 0) return 0;

#if defined(__PXX_VFORK_STUB__)   /* bug-c-s3-idf-c-programs-fail-to-link-vfork */
  pid = vfork();   /* as system(): the child only dup2s, closes and execs */
#else
  pid = fork();
#endif
  if (pid < 0) { close(fds[0]); close(fds[1]); return 0; }
  if (pid == 0) {
    char *argv[4];
    if (reading) { dup2(fds[1], 1); }        /* child writes, parent reads */
    else         { dup2(fds[0], 0); }        /* child reads, parent writes */
    close(fds[0]);
    close(fds[1]);
    argv[0] = (char *)"sh";
    argv[1] = (char *)"-c";
    argv[2] = (char *)command;
    argv[3] = 0;
    execvp("/bin/sh", argv);
    _exit(127);                              /* what a shell reports for "not found" */
  }

  /* Parent: keep one end, and close the other BEFORE returning. */
  if (reading) { close(fds[1]); fp = fdopen(fds[0], "r"); }
  else         { close(fds[0]); fp = fdopen(fds[1], "w"); }
  if (!fp) { close(reading ? fds[0] : fds[1]); return 0; }

  pxx_popens[slot].fp = fp;
  pxx_popens[slot].pid = pid;
  return fp;
}

int pclose(FILE *stream) {
  int i, status = 0, pid = -1;
  if (!stream) { errno = EINVAL; return -1; }
  for (i = 0; i < 16; i++)
    if (pxx_popens[i].fp == stream) { pid = pxx_popens[i].pid; pxx_popens[i].fp = 0; break; }
  if (pid < 0) { errno = EINVAL; return -1; }   /* not one of ours */
  fclose(stream);
  /* EINTR is not failure here: a signal during the wait must not lose the
     child's exit status, which is the whole return value. */
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) return -1;
  }
  return status;                               /* the raw wait status, as glibc */
}

/* fgetpos / fsetpos: ftello / fseeko through fpos_t */
int fgetpos(FILE *stream, fpos_t *pos)
{
  off_t o = ftello(stream);
  if (o < 0) return -1;
  pos->__pos = o;
  return 0;
}

int fsetpos(FILE *stream, const fpos_t *pos)
{
  return fseeko(stream, pos->__pos, SEEK_SET);
}

/* ---- <stdio_ext.h> (see the header: output is unbuffered) ----------------- */

size_t __fpending(FILE *fp) { (void)fp; return 0; }

int __fsetlocking(FILE *fp, int type) {
  int was = fp->lockby ? 2 : 1;   /* FSETLOCKING_BYCALLER : _INTERNAL */
  if (type == 1) fp->lockby = 0;
  else if (type == 2) fp->lockby = 1;
  return was;
}

void _flushlbf(void) { }
