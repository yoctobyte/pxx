/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: time — libc-free calendar + wall/CPU clock.
 *
 * time()/clock() bridge to the Pascal PAL (__pxx_time / __pxx_clock in
 * lib/rtl/pxxcio.pas), which issues a per-arch clock_gettime syscall — so the
 * wall clock works uniformly across x86-64/i386/aarch64/arm32. The calendar
 * routines (gmtime/localtime/mktime/difftime/strftime) are pure integer math,
 * UTC-only (no timezone database), reused unchanged on every target. lua/sqlite
 * reference these; the small lua os-time tests do not currently exercise them,
 * but they must resolve as real symbols on the cross (libc-free) link.
 */

#include <time.h>
#include <signal.h>
#include <stdint.h>
#include <errno.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <errno.h>
#include <sys/time.h>
#include <sys/timeb.h>
#include <stdlib.h>   /* getenv, for $TZ */
#include <ctype.h>
#include <string.h>   /* memset, for the TZ rule state */

extern long long __pxx_time(void);
extern long long __pxx_clock(void);
extern int __pxx_nanosleep(long long sec, long long nsec);
extern int __pxx_clock_gettime(int clk_id, long long *sec, long long *nsec);
extern int __pxx_clock_settime(int clk_id, long long sec, long long nsec);
extern int __pxx_utimensat(int dirfd, const char *path,
                           long long aSec, long long aNsec,
                           long long mSec, long long mNsec, int flags);

/* nanosleep(2): POSIX's -1 with errno on failure, and the unslept remainder in
   `rem` when a signal interrupts the sleep.

   It used to return the PAL's raw result (-4, not -1 with errno = EINTR) and
   zero `rem`. That broke every caller that retries on EINTR: the pxx-built
   rump kernel's rumpuser_clock_sleep loops `while (rv == -1 && errno ==
   EINTR)`, so a sleep interrupted by crtl's own setxid broadcast (pthread.c,
   CRTL_SETXID_SIG, sent to every thread when rumpnic calls setuid) stopped
   with rv = -4, and kpause's KASSERT (rv == 0) panicked the rump kernel at
   every start (Rainyday on real hardware, ford: no network).

   Linux calls the kernel directly, so the kernel fills `rem`. crtl's struct
   timespec is two longs, the kernel's on 64-bit targets and its
   old_timespec32 on i386 and arm, whose nanosleep takes that one. riscv32 has
   no nanosleep (only the time64 calls); it and the other targets keep the PAL's call:
   its negative result is turned into -1/errno, the remainder unknown (zero). */
#if defined(__linux__) && (defined(__x86_64__) || defined(__aarch64__) || \
    defined(__i386__) || defined(__arm__))
#include <sys/syscall.h>
#include <unistd.h>
#define CRTL_NANOSLEEP_SYSCALL 1
#endif

int nanosleep(const struct timespec *req, struct timespec *rem) {
#ifdef CRTL_NANOSLEEP_SYSCALL
  return (int)syscall(SYS_nanosleep, (long)req, (long)rem);
#else
  int r = __pxx_nanosleep((long long)req->tv_sec, (long long)req->tv_nsec);
  if (rem) { rem->tv_sec = 0; rem->tv_nsec = 0; }
  if (r < 0) { errno = -r; return -1; }
  return r;
#endif
}

/* Defined under the __crtl_ name — see the note in include/time.h. */
time_t __crtl_time(time_t *t) {
  time_t now = (time_t)__pxx_time();
  if (t) *t = now;
  return now;
}

clock_t clock(void) { return (clock_t)__pxx_clock(); }

double difftime(time_t end, time_t beginning) {
  return (double)(end - beginning);
}

/* ---- civil-date <-> Unix-seconds (UTC) ---------------------------------- */
/* days_from_civil / civil_from_days: Howard Hinnant's proleptic-Gregorian
   algorithm, valid for the full 64-bit range. */

static long long days_from_civil(long long y, unsigned m, unsigned d) {
  y -= (m <= 2);
  long long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153u * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long long)doe - 719468;
}

static void civil_from_days(long long z, long long *y, unsigned *m, unsigned *d) {
  z += 719468;
  long long era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long yy = (long long)yoe + era * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  *d = doy - (153 * mp + 2) / 5 + 1;
  *m = mp < 10 ? mp + 3 : mp - 9;
  *y = yy + (*m <= 2);
}

static struct tm tm_buf;   /* gmtime/localtime shared static (matches C ABI) */

struct tm *gmtime(const time_t *timer) {
  long long secs = (long long)*timer;
  long long days = secs / 86400;
  long long rem = secs % 86400;
  if (rem < 0) { rem += 86400; days -= 1; }

  tm_buf.tm_hour = (int)(rem / 3600);
  tm_buf.tm_min = (int)((rem % 3600) / 60);
  tm_buf.tm_sec = (int)(rem % 60);

  /* 1970-01-01 was a Thursday (wday 4). */
  int wd = (int)((days % 7 + 4) % 7);
  if (wd < 0) wd += 7;
  tm_buf.tm_wday = wd;

  long long y; unsigned m, d;
  civil_from_days(days, &y, &m, &d);
  tm_buf.tm_year = (int)(y - 1900);
  tm_buf.tm_mon = (int)m - 1;
  tm_buf.tm_mday = (int)d;
  tm_buf.tm_yday = (int)(days - days_from_civil(y, 1, 1));
  tm_buf.tm_isdst = 0;
  tm_buf.tm_gmtoff = 0;
  tm_buf.tm_zone = "GMT";
  return &tm_buf;
}

/* ---- timezone: the UTC offset in effect at an instant --------------------
 *
 * localtime() used to be gmtime(), so every local timestamp a program printed
 * was UTC — silently, since 22:13 is as plausible as 23:13. Measured against
 * gcc: Europe/Amsterdam was off by an hour, America/New_York by five.
 *
 * The source is the TZif file (RFC 8536) that $TZ or /etc/localtime names, NOT
 * the POSIX TZ rule string. That is deliberate: parsing a TZ string's leading
 * offset while skipping its DST rule gives an answer right for half the year
 * and wrong for the other half with nothing to say which, which is worse than
 * an honest uniform UTC. A TZif file carries PRECOMPUTED transitions, so DST
 * falls out of a binary search rather than rule evaluation.
 *
 * If anything fails — no file, unreadable, bad magic, truncated — the offset is
 * 0 and behaviour is exactly what it was before. A missing timezone database
 * must not break the clock. */

#define PXX_TZ_BUFSZ 8192

static char pxx_tz_buf[PXX_TZ_BUFSZ];
static long pxx_tz_len = 0;
static int pxx_tz_loaded = 0;

extern int __pxx_open(const char *path, int flags, int mode);
extern long __pxx_read(int fd, void *buf, unsigned long n);
extern int __pxx_close(int fd);

/* TZif counts are UNSIGNED 32-bit; utoff is SIGNED. Two readers, because one
   that ignored the difference made America/New_York's -18000 (0xFFFFB9B0) read
   back as 4294948784 on a 64-bit long — and Europe/Amsterdam's +3600 still
   worked, so a one-zone test would have passed. */
static long pxx_be32u(const unsigned char *p) {
  return ((long)p[0] << 24) | ((long)p[1] << 16) | ((long)p[2] << 8) | (long)p[3];
}

static long pxx_be32s(const unsigned char *p) {
  long v = pxx_be32u(p);
  if (v & 0x80000000L) v -= 0x100000000L;      /* sign-extend the int32 */
  return v;
}

static long long pxx_be64(const unsigned char *p) {
  long long v = 0; int i;
  for (i = 0; i < 8; i++) v = (v << 8) | (long long)p[i];
  return v;
}

/* ---- POSIX TZ rule strings: std offset [dst [offset] [,start[/time],end[/time]]]
 *
 * When $TZ names no readable zone file it is a POSIX rule, e.g.
 * `EET-2EEST,M3.5.0/3,M10.5.0/4' or `UTC-3' -- the form a system without a
 * zoneinfo database (Rainyday, an installer) is configured with, and what
 * busybox's date tests use. The WHOLE rule is evaluated, DST included, so the
 * half-the-year failure the note above refuses cannot happen: an offset with
 * a DST name and no rule takes glibc's default (M3.2.0,M11.1.0), and a string
 * that does not parse is UTC, as before.
 * bug-c-crtl-localtime-ignores-a-posix-tz-rule-string */
struct pxx_tzdate { int kind; int m, w, d, n; long secs; };  /* kind: 'M', 'J', 'D' */
static struct {
  int valid, hasdst;
  long stdoff, dstoff;               /* seconds EAST of UTC (TZif's sign) */
  char stdname[16], dstname[16];
  struct pxx_tzdate start, end;
} pxx_tzr;

static const char *pxx_tzr_name(const char *p, char *out) {
  int n = 0;
  if (*p == '<') {                   /* quoted: <+03>, <UTC-3> */
    p++;
    while (*p && *p != '>') { if (n < 15) out[n++] = *p; p++; }
    if (*p != '>') return 0;
    p++;
  } else {
    while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) { if (n < 15) out[n++] = *p; p++; }
  }
  out[n] = 0;
  return n >= 3 ? p : 0;
}

/* [+-]hh[:mm[:ss]] -> seconds; POSIX's sign is WEST-positive, returned as is */
static const char *pxx_tzr_time(const char *p, long *out) {
  long sign = 1, h = 0, m = 0, sec = 0;
  if (*p == '+') p++; else if (*p == '-') { sign = -1; p++; }
  if (*p < '0' || *p > '9') return 0;
  while (*p >= '0' && *p <= '9') h = h * 10 + (*p++ - '0');
  if (*p == ':') { p++; while (*p >= '0' && *p <= '9') m = m * 10 + (*p++ - '0'); }
  if (*p == ':') { p++; while (*p >= '0' && *p <= '9') sec = sec * 10 + (*p++ - '0'); }
  *out = sign * (h * 3600 + m * 60 + sec);
  return p;
}

static const char *pxx_tzr_num(const char *p, int *out) {
  int v = 0;
  if (*p < '0' || *p > '9') return 0;
  while (*p >= '0' && *p <= '9') v = v * 10 + (*p++ - '0');
  *out = v;
  return p;
}

static const char *pxx_tzr_date(const char *p, struct pxx_tzdate *d) {
  d->secs = 7200;                    /* default transition time 02:00 */
  if (*p == 'M') {
    d->kind = 'M';
    if (!(p = pxx_tzr_num(p + 1, &d->m)) || *p != '.') return 0;
    if (!(p = pxx_tzr_num(p + 1, &d->w)) || *p != '.') return 0;
    if (!(p = pxx_tzr_num(p + 1, &d->d))) return 0;
    if (d->m < 1 || d->m > 12 || d->w < 1 || d->w > 5 || d->d > 6) return 0;
  } else if (*p == 'J') {
    d->kind = 'J';
    if (!(p = pxx_tzr_num(p + 1, &d->n)) || d->n < 1 || d->n > 365) return 0;
  } else {
    d->kind = 'D';
    if (!(p = pxx_tzr_num(p, &d->n)) || d->n > 365) return 0;
  }
  if (*p == '/' && !(p = pxx_tzr_time(p + 1, &d->secs))) return 0;
  return p;
}

static int pxx_tzr_parse(const char *p) {
  long v;
  memset(&pxx_tzr, 0, sizeof(pxx_tzr));
  if (!(p = pxx_tzr_name(p, pxx_tzr.stdname))) return 0;
  if (!(p = pxx_tzr_time(p, &v))) return 0;
  pxx_tzr.stdoff = -v;
  if (*p) {
    if (!(p = pxx_tzr_name(p, pxx_tzr.dstname))) return 0;
    pxx_tzr.hasdst = 1;
    pxx_tzr.dstoff = pxx_tzr.stdoff + 3600;
    if (*p && *p != ',') {
      if (!(p = pxx_tzr_time(p, &v))) return 0;
      pxx_tzr.dstoff = -v;
    }
    if (*p == ',') {
      if (!(p = pxx_tzr_date(p + 1, &pxx_tzr.start)) || *p != ',') return 0;
      if (!(p = pxx_tzr_date(p + 1, &pxx_tzr.end))) return 0;
    } else {                         /* glibc's default rule: US since 2007 */
      pxx_tzr.start.kind = 'M'; pxx_tzr.start.m = 3; pxx_tzr.start.w = 2; pxx_tzr.start.d = 0; pxx_tzr.start.secs = 7200;
      pxx_tzr.end.kind = 'M'; pxx_tzr.end.m = 11; pxx_tzr.end.w = 1; pxx_tzr.end.d = 0; pxx_tzr.end.secs = 7200;
    }
  }
  if (*p) return 0;
  pxx_tzr.valid = 1;
  return 1;
}

static int pxx_tzr_leap(long long y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

/* days from 1970-01-01 to January 1st of year y */
static long long pxx_tzr_jan1(long long y) {
  long long d = 0, i;
  if (y >= 1970) { for (i = 1970; i < y; i++) d += 365 + pxx_tzr_leap(i); }
  else { for (i = y; i < 1970; i++) d -= 365 + pxx_tzr_leap(i); }
  return d;
}

/* the transition instant in year y as LOCAL seconds since the epoch */
static long long pxx_tzr_when(long long y, const struct pxx_tzdate *d) {
  static const int mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  long long day = pxx_tzr_jan1(y);
  int i, first_wday, mday, dim;
  if (d->kind == 'J') {
    day += d->n - 1;
    if (pxx_tzr_leap(y) && d->n >= 60) day++;      /* Jn never counts Feb 29 */
  } else if (d->kind == 'D') {
    day += d->n;
  } else {
    for (i = 0; i < d->m - 1; i++) day += mdays[i] + (i == 1 && pxx_tzr_leap(y));
    first_wday = (int)(((day % 7) + 7 + 4) % 7);  /* 1970-01-01 was a Thursday */
    mday = 1 + (d->d - first_wday + 7) % 7 + (d->w - 1) * 7;
    dim = mdays[d->m - 1] + (d->m == 2 && pxx_tzr_leap(y));
    while (mday > dim) mday -= 7;                  /* w=5: the last one */
    day += mday - 1;
  }
  return day * 86400 + d->secs;
}

static void pxx_tzr_lookup(long long t, long *poff, int *pisdst, const char **pabbr) {
  long long y, days, a, b;
  int dst = 0;
  if (pxx_tzr.hasdst) {
    days = (t + pxx_tzr.stdoff) / 86400;
    if ((t + pxx_tzr.stdoff) % 86400 < 0) days--;
    y = 1970 + days / 366;                         /* then walk to the year */
    while (pxx_tzr_jan1(y + 1) <= days) y++;
    while (pxx_tzr_jan1(y) > days) y--;
    a = pxx_tzr_when(y, &pxx_tzr.start) - pxx_tzr.stdoff;   /* start: in std time */
    b = pxx_tzr_when(y, &pxx_tzr.end) - pxx_tzr.dstoff;     /* end: in DST */
    dst = a < b ? (t >= a && t < b) : !(t >= b && t < a);   /* southern zones wrap */
  }
  if (poff) *poff = dst ? pxx_tzr.dstoff : pxx_tzr.stdoff;
  if (pisdst) *pisdst = dst;
  if (pabbr) *pabbr = dst ? pxx_tzr.dstname : pxx_tzr.stdname;
}

/* Read $TZ's zoneinfo file, else /etc/localtime. A TZ of "UTC" needs no file
   and is the common case in test harnesses, so it short-circuits. A TZ that
   names no readable file is tried as a POSIX rule string (above). */
static void pxx_tz_load(void) {
  int fd; long got; const char *tz;
  char path[256]; int i, j;
  if (pxx_tz_loaded) return;
  pxx_tz_loaded = 1;
  pxx_tzr.valid = 0;
  tz = getenv("TZ");
  /* POSIX's `:name` form is how systemd and many scripts spell it; glibc reads
     the name after the colon exactly as the bare form, and an absolute name is
     the file itself. A TZ that is SET but empty (`TZ=` or `TZ=:`) is UTC in
     glibc, not the system default; only an unset TZ reads /etc/localtime. */
  if (tz && tz[0] == ':') tz++;
  if (tz && tz[0] == 0) return;
  if (tz && tz[0] == 'U' && tz[1] == 'T' && tz[2] == 'C' && tz[3] == 0) return;
  if (tz && tz[0]) {
    const char *pre = tz[0] == '/' ? "" : "/usr/share/zoneinfo/";
    for (i = 0; pre[i]; i++) path[i] = pre[i];
    for (j = 0; tz[j] && i + j + 1 < (int)sizeof(path); j++) path[i + j] = tz[j];
    path[i + j] = 0;
    fd = __pxx_open(path, 0, 0);
    if (fd < 0) { pxx_tzr_parse(tz); return; }
  } else {
    fd = __pxx_open("/etc/localtime", 0, 0);
  }
  if (fd < 0) return;
  got = __pxx_read(fd, pxx_tz_buf, PXX_TZ_BUFSZ);
  __pxx_close(fd);
  if (got > 0) pxx_tz_len = got;
}

/* The zone in effect at `t`, from the loaded TZif: the UTC offset in seconds,
   the DST flag, and the abbreviation. Everything is 0/NULL on any problem.

   This is ONE walk of the file rather than three, because the three answers
   come from the same ttinfo record and reading it three times is three chances
   to disagree about which record it was. */
static void pxx_tz_lookup(long long t, long *poff, int *pisdst,
                          const char **pabbr) {
  const unsigned char *b = (const unsigned char *)pxx_tz_buf;
  long len, isutcnt, isstdcnt, leapcnt, timecnt, typecnt, charcnt;
  long off, v1size, i, lo, hi, idx, tsz, desig;
  int ver;
  if (poff) *poff = 0;
  if (pisdst) *pisdst = 0;
  if (pabbr) *pabbr = 0;
  pxx_tz_load();
  if (pxx_tzr.valid) { pxx_tzr_lookup(t, poff, pisdst, pabbr); return; }
  len = pxx_tz_len;
  if (len < 44) return;
  if (b[0] != 'T' || b[1] != 'Z' || b[2] != 'i' || b[3] != 'f') return;
  ver = b[4];

  isutcnt = pxx_be32u(b + 20); isstdcnt = pxx_be32u(b + 24);
  leapcnt = pxx_be32u(b + 28); timecnt  = pxx_be32u(b + 32);
  typecnt = pxx_be32u(b + 36); charcnt  = pxx_be32u(b + 40);

  tsz = 4;                       /* transition-time width: 4 in v1, 8 in v2+ */
  if (ver == '2' || ver == '3' || ver == '4') {
    /* skip the 32-bit block and its header, then re-read the 64-bit counts */
    v1size = 44 + timecnt * 4 + timecnt + typecnt * 6 + charcnt
           + leapcnt * 8 + isstdcnt + isutcnt;
    if (v1size + 44 > len) return;
    b += v1size;
    len -= v1size;
    if (b[0] != 'T' || b[1] != 'Z' || b[2] != 'i' || b[3] != 'f') return;
    isutcnt = pxx_be32u(b + 20); isstdcnt = pxx_be32u(b + 24);
    leapcnt = pxx_be32u(b + 28); timecnt  = pxx_be32u(b + 32);
    typecnt = pxx_be32u(b + 36); charcnt  = pxx_be32u(b + 40);
    tsz = 8;
  }
  off = 44;
  if (off + timecnt * tsz + timecnt + typecnt * 6 + charcnt > len) return;

  /* largest transition <= t; before the first, use type 0 */
  idx = -1;
  if (tsz == 8) {
    lo = 0; hi = timecnt - 1;
    while (lo <= hi) {
      long mid = lo + (hi - lo) / 2;
      if (pxx_be64(b + off + mid * 8) <= t) { idx = mid; lo = mid + 1; }
      else hi = mid - 1;
    }
  } else {
    for (i = 0; i < timecnt; i++) {
      long tt = pxx_be32s(b + off + i * 4);
      if ((long long)tt <= t) idx = i; else break;
    }
  }
  if (idx < 0) i = 0;
  else i = b[off + timecnt * tsz + idx];
  if (i < 0 || i >= typecnt) return;

  if (poff) *poff = pxx_be32s(b + off + timecnt * tsz + timecnt + i * 6);
  if (pisdst) *pisdst = b[off + timecnt * tsz + timecnt + i * 6 + 4] ? 1 : 0;
  if (pabbr) {
    desig = b[off + timecnt * tsz + timecnt + i * 6 + 5];
    if (desig >= 0 && desig < charcnt)
      *pabbr = (const char *)(b + off + timecnt * tsz + timecnt
                              + typecnt * 6 + desig);
  }
}

/* ---- tzset(3) and the three globals it publishes -------------------------
 *
 * busybox calls tzset() at the top of eight translation units (httpd, telnetd,
 * ts, rtc, dhcpc, fallocate, switch_root, tls_sp_c32 through libbb), so its
 * absence was not one applet's problem -- it was 8 of 400 objects.
 *
 * `timezone' is POSIX's, and its sign is the trap: it is seconds WEST of UTC
 * for STANDARD time, i.e. the negation of the TZif utoff. Europe/Amsterdam is
 * utoff +3600 and timezone -3600. Getting that backwards is a two-hour error
 * that looks like a plausible time.
 *
 * `tzname' and `daylight' describe the ZONE, not the instant, so they are read
 * by scanning the ttinfo records for a standard one and a DST one rather than
 * from whichever record is in effect right now -- otherwise tzname[1] would be
 * empty for half the year in a zone that plainly has summer time.
 *
 * The pointers are into pxx_tz_buf, which is static and lives as long as the
 * process, so nothing is copied. A zone with no DST record leaves tzname[1]
 * pointing at tzname[0], which is what glibc does. */
char *tzname[2] = { (char *)"UTC", (char *)"UTC" };
long timezone = 0;
int daylight = 0;

void tzset(void) {
  const unsigned char *b;
  long len, isutcnt, isstdcnt, leapcnt, timecnt, typecnt, charcnt;
  long off, v1size, i, tsz, desig, ut;
  int ver, isdst, sawstd, sawdst;
  static char utc_name[4] = { 'U', 'T', 'C', 0 };

  /* Re-read: a program may set TZ and call tzset() precisely to change zone,
     which is the only reason this function exists rather than the lazy load
     localtime() already does. */
  pxx_tz_loaded = 0;
  pxx_tz_len = 0;
  tzname[0] = utc_name;
  tzname[1] = utc_name;
  timezone = 0;
  daylight = 0;
  pxx_tz_load();
  if (pxx_tzr.valid) {
    tzname[0] = pxx_tzr.stdname;
    tzname[1] = pxx_tzr.hasdst ? pxx_tzr.dstname : pxx_tzr.stdname;
    timezone = -pxx_tzr.stdoff;
    daylight = pxx_tzr.hasdst;
    return;
  }

  b = (const unsigned char *)pxx_tz_buf;
  len = pxx_tz_len;
  if (len < 44) return;
  if (b[0] != 'T' || b[1] != 'Z' || b[2] != 'i' || b[3] != 'f') return;
  ver = b[4];
  isutcnt = pxx_be32u(b + 20); isstdcnt = pxx_be32u(b + 24);
  leapcnt = pxx_be32u(b + 28); timecnt  = pxx_be32u(b + 32);
  typecnt = pxx_be32u(b + 36); charcnt  = pxx_be32u(b + 40);
  tsz = 4;
  if (ver == '2' || ver == '3' || ver == '4') {
    v1size = 44 + timecnt * 4 + timecnt + typecnt * 6 + charcnt
           + leapcnt * 8 + isstdcnt + isutcnt;
    if (v1size + 44 > len) return;
    b += v1size;
    len -= v1size;
    if (b[0] != 'T' || b[1] != 'Z' || b[2] != 'i' || b[3] != 'f') return;
    isutcnt = pxx_be32u(b + 20); isstdcnt = pxx_be32u(b + 24);
    leapcnt = pxx_be32u(b + 28); timecnt  = pxx_be32u(b + 32);
    typecnt = pxx_be32u(b + 36); charcnt  = pxx_be32u(b + 40);
    tsz = 8;
  }
  off = 44;
  if (off + timecnt * tsz + timecnt + typecnt * 6 + charcnt > len) return;

  /* Walk the TRANSITIONS BACKWARDS, not the type table forwards. The type
     table is in file order and its first entry is the zone's oldest record --
     for Europe/Amsterdam that is LMT, +1172 seconds of Local Mean Time from
     before 1900. Reading the first standard-looking type gave
     `LMT NST -1172' where glibc says `CET CEST -3600': a plausible-looking
     answer, the wrong century. What POSIX means by "the current zone" is the
     types in effect NOW, so take the most recent standard transition and the
     most recent DST one. */
  sawstd = 0; sawdst = 0;
  for (i = timecnt - 1; i >= 0 && !(sawstd && sawdst); i--) {
    const unsigned char *tt;
    long ti = b[off + timecnt * tsz + i];
    if (ti < 0 || ti >= typecnt) continue;
    tt = b + off + timecnt * tsz + timecnt + ti * 6;
    ut = pxx_be32s(tt);
    isdst = tt[4] ? 1 : 0;
    desig = tt[5];
    if (desig < 0 || desig >= charcnt) continue;
    if (!isdst && !sawstd) {
      sawstd = 1;
      timezone = -ut;                        /* POSIX: seconds WEST of UTC */
      tzname[0] = (char *)(b + off + timecnt * tsz + timecnt
                           + typecnt * 6 + desig);
    } else if (isdst && !sawdst) {
      sawdst = 1;
      daylight = 1;
      tzname[1] = (char *)(b + off + timecnt * tsz + timecnt
                           + typecnt * 6 + desig);
    }
  }
  /* A zone with NO transitions at all (UTC itself, and the fixed-offset zones)
     has its one and only answer in type 0. */
  if (!sawstd && typecnt > 0) {
    const unsigned char *tt = b + off + timecnt * tsz + timecnt;
    ut = pxx_be32s(tt);
    desig = tt[5];
    if (desig >= 0 && desig < charcnt) {
      timezone = -ut;
      tzname[0] = (char *)(b + off + timecnt * tsz + timecnt
                           + typecnt * 6 + desig);
    }
  }
  if (!sawdst) tzname[1] = tzname[0];
}

struct tm *localtime(const time_t *timer) {
  time_t shifted;
  struct tm *r;
  long off;
  int isdst;
  const char *abbr;
  if (!timer) return gmtime(timer);
  /* ONE lookup for all three answers -- they come from the same ttinfo
     record, and asking twice is two chances to disagree about which. */
  pxx_tz_lookup((long long)*timer, &off, &isdst, &abbr);
  shifted = (time_t)(*timer + (time_t)off);
  r = gmtime(&shifted);
  r->tm_isdst = isdst;
  r->tm_gmtoff = off;
  r->tm_zone = abbr ? abbr : "UTC";
  return r;
}

/* Reentrant variants (POSIX): fill the caller's buffer, no shared static. */
struct tm *gmtime_r(const time_t *timer, struct tm *result) {
  *result = *gmtime(timer);
  return result;
}
struct tm *localtime_r(const time_t *timer, struct tm *result) {
  *result = *localtime(timer);
  return result;
}

/* The broken-down fields read as UTC: seconds since the epoch, the struct
   left alone. timegm and mktime both start here. */
static long long pxx_tm_as_utc(const struct tm *tm) {
  long long y = (long long)tm->tm_year + 1900;
  long long days;
  int mon = tm->tm_mon % 12;
  /* a month outside 0..11 moves the year: `tm_mon -= 5` in January
     (bug-c-mktime-does-not-normalise-the-month) */
  y += tm->tm_mon / 12;
  if (mon < 0) { mon += 12; y--; }
  days = days_from_civil(y, (unsigned)(mon + 1), 1) + tm->tm_mday - 1;
  return days * 86400 + (long long)tm->tm_hour * 3600
       + (long long)tm->tm_min * 60 + tm->tm_sec;
}

/* mktime(3): the fields are LOCAL time, the inverse of localtime. It was UTC
   (written before localtime read the zone, and never revisited), so on a CET
   box `touch -t 01231234' stamped 13:34: the value went in as UTC and came
   back out through localtime's +1h (bug-c-toybox-test-suite-failures).

   Local = UTC + off(t), and off depends on the t being solved for. Guess with
   the offset at the fields-as-UTC instant, then once more at the result: that
   settles every instant except the hour a DST change skips or repeats, where
   the second lookup picks a side. tm_isdst >= 0 that disagrees with what the
   zone says for that instant shifts by the zone's own DST step, as glibc
   does (`isdst=0' in July reads the fields as standard time). */
time_t mktime(struct tm *tm) {
  long long u = pxx_tm_as_utc(tm);
  long off1, off2;
  int dst1, dst2;
  long long t;
  tzset();                       /* POSIX: as if tzset() were called */
  pxx_tz_lookup(u, &off1, &dst1, 0);
  t = u - off1;
  pxx_tz_lookup(t, &off2, &dst2, 0);
  if (off2 != off1) {
    t = u - off2;
    pxx_tz_lookup(t, &off1, &dst1, 0);
  } else {
    dst1 = dst2;
  }
  /* NOT guarded on `daylight': glibc shifts a zone with no DST too (TZ=UTC
     with tm_isdst=1 comes back an hour earlier), and gcc is the reference. */
  if (tm->tm_isdst >= 0 && (tm->tm_isdst > 0) != (dst1 != 0)) {
    /* Read the fields at the offset of the kind ASKED for. Standard is
       -timezone (POSIX keeps it as seconds WEST); DST is taken as one hour
       ahead of it. That is true of nearly every zone; Lord Howe's 30-minute
       step is the known exception, and it is the only answer this has. */
    long std = (long)(-timezone);
    t = u - (tm->tm_isdst > 0 ? std + 3600 : std);
  }
  {
    /* the buffer gmtime and localtime return is theirs: C lets no other
       function change it, and strftime's %s comes by here */
    time_t tt = (time_t)t;
    struct tm keep = tm_buf;
    int own = tm == &tm_buf;
    localtime(&tt);
    if (!own) { *tm = tm_buf; tm_buf = keep; }
    return tt;
  }
}

/* ---- strftime: the subset lua os.date emits ----------------------------- */

static const char *wday_abbr[7] =
  { "Sun","Mon","Tue","Wed","Thu","Fri","Sat" };
static const char *wday_full[7] =
  { "Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday" };
static const char *mon_abbr[12] =
  { "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec" };
static const char *mon_full[12] =
  { "January","February","March","April","May","June","July","August",
    "September","October","November","December" };

/* clock_gettime was declared in <time.h> with no body here, so it bound to
   libc.so.6 through the unresolved-extern fallback — correct output on a glibc
   host, and a DT_NEEDED on a binary that is supposed to be self-contained.
   Found by tools/crtl_decl_probe.sh; the linkage, not the values, was wrong. */
int clock_gettime(int clk_id, struct timespec *tp) {
  long long sec = 0, nsec = 0;
  int r = __pxx_clock_gettime(clk_id, &sec, &nsec);
  if (r < 0) { errno = EINVAL; return -1; }
  if (tp) { tp->tv_sec = (long)sec; tp->tv_nsec = (long)nsec; }
  return 0;
}

/* ftime (<sys/timeb.h>): the realtime clock to the millisecond. timezone and
   dstflag are 0, as glibc gives them. */
int ftime(struct timeb *tp) {
  struct timespec ts;
  if (clock_gettime(CLOCK_REALTIME, &ts) != 0) return -1;
  tp->time = ts.tv_sec;
  tp->millitm = (unsigned short)(ts.tv_nsec / 1000000);
  tp->timezone = 0;
  tp->dstflag = 0;
  return 0;
}

/* C11 7.27.2.5, as glibc: TIME_UTC reads CLOCK_REALTIME; any other base, or
   a failed read, returns 0. */
int timespec_get(struct timespec *ts, int base) {
  if (base != TIME_UTC || clock_gettime(CLOCK_REALTIME, ts) != 0) return 0;
  return base;
}

/* clock_nanosleep(2) over nanosleep: an absolute deadline (TIMER_ABSTIME)
   becomes the time left on that clock, and a deadline already past returns at
   once. The result is the error number, 0 on success. */
int clock_nanosleep(clockid_t clk, int flags, const struct timespec *req, struct timespec *rem) {
  struct timespec now, d;
  if (req->tv_nsec < 0 || req->tv_nsec >= 1000000000L) return EINVAL;
  if (!(flags & TIMER_ABSTIME)) {
    if (clock_gettime(clk, &now) != 0) return EINVAL;
    return nanosleep(req, rem) == 0 ? 0 : errno;
  }
  if (clock_gettime(clk, &now) != 0) return EINVAL;
  d.tv_sec = req->tv_sec - now.tv_sec;
  d.tv_nsec = req->tv_nsec - now.tv_nsec;
  if (d.tv_nsec < 0) { d.tv_nsec += 1000000000L; d.tv_sec--; }
  if (d.tv_sec < 0) return 0;
  return nanosleep(&d, 0) == 0 ? 0 : errno;
}

/* ---- asctime / ctime / timegm ------------------------------------------- */

/* timegm(3): the inverse of gmtime — a struct tm interpreted as UTC, with the
   struct normalised in place. mktime is the LOCAL-time inverse; this one is the
   same arithmetic without the zone. Was missing entirely — a program calling it hit
   "call to undeclared function". */
time_t timegm(struct tm *tm) {
  time_t t = (time_t)pxx_tm_as_utc(tm);
  *tm = *gmtime(&t);
  return t;
}

/* asctime(3) / ctime(3), C99 7.23.3.1. The format is FIXED by the standard —
   "Www Mmm dd hh:mm:ss yyyy\n", 26 bytes with the NUL, mday space-padded and
   the time fields zero-padded — so this is written out literally rather than
   through strftime, which has no %e-with-leading-space-in-a-fixed-layout form.
   Both were missing; ctime(&t) is the one-liner everyone reaches for first. */
static char asctime_buf[32];

static char *two_digits(char *p, int v, char pad) {
  if (v < 0 || v > 99) v = 0;
  *p++ = (v < 10) ? pad : (char)('0' + v / 10);
  *p++ = (char)('0' + v % 10);
  return p;
}

char *asctime_r(const struct tm *tm, char *buf) {
  int wd = tm->tm_wday, mo = tm->tm_mon, year = tm->tm_year + 1900;
  char *p = buf;
  int i, neg = 0;
  char yb[16];
  int yn = 0;
  if (wd < 0 || wd > 6) wd = 0;
  if (mo < 0 || mo > 11) mo = 0;
  for (i = 0; i < 3; i++) *p++ = wday_abbr[wd][i];
  *p++ = ' ';
  for (i = 0; i < 3; i++) *p++ = mon_abbr[mo][i];
  *p++ = ' ';
  p = two_digits(p, tm->tm_mday, ' ');     /* SPACE-padded, not zero-padded */
  *p++ = ' ';
  p = two_digits(p, tm->tm_hour, '0');
  *p++ = ':';
  p = two_digits(p, tm->tm_min, '0');
  *p++ = ':';
  p = two_digits(p, tm->tm_sec, '0');
  *p++ = ' ';
  if (year < 0) { neg = 1; year = -year; }
  do { yb[yn++] = (char)('0' + year % 10); year /= 10; } while (year);
  while (yn < 4) yb[yn++] = '0';           /* the standard layout is 4 digits */
  if (neg) *p++ = '-';
  while (yn > 0) *p++ = yb[--yn];
  *p++ = '\n';
  *p = '\0';
  return buf;
}

char *asctime(const struct tm *tm) {
  return asctime_r(tm, asctime_buf);
}

char *ctime_r(const time_t *timer, char *buf) {
  return asctime_r(localtime(timer), buf);
}

char *ctime(const time_t *timer) {
  return asctime(localtime(timer));
}

/* `trunc` is set when a byte could not be written. strftime must return 0 on
   overflow (C99 7.23.3.5) rather than the truncated length, so every writer has
   to say whether it dropped anything — silently stopping at `end` is what made
   strftime(b, 4, "%Y", ...) return 3 and hand back "200" as if it were a year. */
static char *put_str(char *p, char *end, const char *s, int *trunc) {
  while (*s) {
    if (p < end) *p++ = *s++;
    else { *trunc = 1; return p; }
  }
  return p;
}

static char *put_num(char *p, char *end, int v, int width, int *trunc) {
  char tmp[16];
  int n = 0, neg = v < 0;
  unsigned u = neg ? (unsigned)(-v) : (unsigned)v;
  do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (n < width) tmp[n++] = '0';
  if (neg) { if (p < end) *p++ = '-'; else { *trunc = 1; return p; } }
  while (n > 0) {
    if (p < end) *p++ = tmp[--n];
    else { *trunc = 1; return p; }
  }
  return p;
}

/* Space-padded, for %e %k %l: glibc writes " 3", not "3" or "03". */
static char *put_spnum(char *p, char *end, int v, int width, int *trunc) {
  char tmp[16];
  int n = 0;
  unsigned u = v < 0 ? 0u : (unsigned)v;
  do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  while (n < width) tmp[n++] = ' ';
  while (n > 0) {
    if (p < end) *p++ = tmp[--n];
    else { *trunc = 1; return p; }
  }
  return p;
}

/* A conversion that is shorthand for a longer format (%T %D %F %R %r %c %x
   %X): expanded through strftime itself into a scratch buffer, then copied. */
static char *put_fmt(char *p, char *end, const char *f, const struct tm *tm, int *trunc) {
  char tmp[64];
  if (strftime(tmp, sizeof tmp, f, tm) == 0 && *f) { *trunc = 1; return p; }
  return put_str(p, end, tmp, trunc);
}

/* ISO 8601 weekday 1..7 and the Sunday/Monday-based week numbers. */
static int wk_sun(const struct tm *tm) { return (tm->tm_yday + 7 - (tm->tm_wday & 7)) / 7; }
static int wk_mon(const struct tm *tm) { return (tm->tm_yday + 7 - ((tm->tm_wday + 6) % 7)) / 7; }

static int iso_weeks(int y) {          /* 52 or 53: whether 1 January or 31 December is a Thursday */
  int a = (y + y / 4 - y / 100 + y / 400) % 7, b;
  y--;
  b = (y + y / 4 - y / 100 + y / 400) % 7;
  return a == 4 || b == 3 ? 53 : 52;
}

/* ISO 8601 week number; *y becomes the year the week belongs to */
static int iso_week(const struct tm *tm, int *y) {
  int w = (tm->tm_yday + 11 - (tm->tm_wday ? tm->tm_wday : 7)) / 7;
  *y = tm->tm_year + 1900;
  if (w < 1) { --*y; return iso_weeks(*y); }
  if (w > iso_weeks(*y)) { ++*y; return 1; }
  return w;
}

/* glibc's `%-d`, `%_d`, `%05d`, `%^a`, `%#Z`: the plain conversion, repadded or
   in another case. *fmt is behind the `%` and is left on the conversion.
   feature-crtl-strftime-flags */
static char *put_flagged(char *p, char *end, const char **fmt, const struct tm *tm, int *trunc) {
  const char *f = *fmt;
  char pad = 0, one[3], tmp[128], *t = tmp;
  int up = 0, swap = 0, width = -1, n, num;
  for (;; f++) {
    if (*f == '-' || *f == '_' || *f == '0') pad = *f;
    else if (*f == '^') up = 1;
    else if (*f == '#') swap = 1;
    else break;
  }
  if (*f >= '0' && *f <= '9') for (width = 0; *f >= '0' && *f <= '9'; f++) width = width * 10 + (*f - '0');
  if (*f == 'E' || *f == 'O') f++;               /* the C locale has no other digits or eras */
  *fmt = f;
  if (!*f) return p;
  one[0] = '%'; one[1] = *f; one[2] = 0;
  if (strftime(tmp, sizeof tmp, one, tm) == 0) return p;
  num = strchr("CdeHIjklmMsSuUVwWyYgG", *f) != 0;
  for (n = 0; tmp[n]; n++) {
    if (swap && (*f == 'p' || *f == 'Z')) tmp[n] = (char)tolower((unsigned char)tmp[n]);
    else if (up || swap) tmp[n] = (char)toupper((unsigned char)tmp[n]);
  }
  if (num) {
    if (width < 0) width = pad == '-' ? 0 : n;
    if (!pad) pad = tmp[0] == ' ' || *f == 'e' || *f == 'k' || *f == 'l' ? '_' : '0';
    while ((*t == '0' || *t == ' ') && t[1]) { t++; n--; }
  }
  if (pad == '0' && *t == '-') { if (p < end) *p++ = *t++; else *trunc = 1; n--; width--; }
  for (; n < width && pad != '-' && !*trunc; width--) if (p < end) *p++ = pad == '0' ? '0' : ' '; else *trunc = 1;
  return *trunc ? p : put_str(p, end, t, trunc);
}

size_t strftime(char *s, size_t max, const char *fmt, const struct tm *tm) {
  char *p = s;
  char *end = s + (max ? max - 1 : 0);
  int wd = tm->tm_wday & 7, mo = tm->tm_mon;
  int trunc = 0;
  if (wd < 0 || wd > 6) wd = 0;
  if (mo < 0 || mo > 11) mo = 0;
  if (max == 0) return 0;

  while (*fmt) {
    if (*fmt != '%') { if (p < end) *p++ = *fmt; else { trunc = 1; break; } fmt++; continue; }
    fmt++;
    switch (*fmt) {
      case 'a': p = put_str(p, end, wday_abbr[wd], &trunc); break;
      case 'A': p = put_str(p, end, wday_full[wd], &trunc); break;
      case 'b': case 'h': p = put_str(p, end, mon_abbr[mo], &trunc); break;
      case 'B': p = put_str(p, end, mon_full[mo], &trunc); break;
      case 'd': p = put_num(p, end, tm->tm_mday, 2, &trunc); break;
      case 'e': p = put_spnum(p, end, tm->tm_mday, 2, &trunc); break;
      case 'k': p = put_spnum(p, end, tm->tm_hour, 2, &trunc); break;
      case 'l': { int h = tm->tm_hour % 12; if (!h) h = 12;
                  p = put_spnum(p, end, h, 2, &trunc); } break;
      case 'C': p = put_num(p, end, (tm->tm_year + 1900) / 100, 2, &trunc); break;
      case 'u': p = put_num(p, end, wd == 0 ? 7 : wd, 0, &trunc); break;
      case 'U': p = put_num(p, end, wk_sun(tm), 2, &trunc); break;
      case 'W': p = put_num(p, end, wk_mon(tm), 2, &trunc); break;
      case 'P': p = put_str(p, end, tm->tm_hour < 12 ? "am" : "pm", &trunc); break;
      case 'n': if (p < end) *p++ = '\n'; else trunc = 1; break;
      case 't': if (p < end) *p++ = '\t'; else trunc = 1; break;
      case 'T': p = put_fmt(p, end, "%H:%M:%S", tm, &trunc); break;
      case 'X': p = put_fmt(p, end, "%H:%M:%S", tm, &trunc); break;
      case 'R': p = put_fmt(p, end, "%H:%M", tm, &trunc); break;
      case 'r': p = put_fmt(p, end, "%I:%M:%S %p", tm, &trunc); break;
      case 'D': p = put_fmt(p, end, "%m/%d/%y", tm, &trunc); break;
      case 'x': p = put_fmt(p, end, "%m/%d/%y", tm, &trunc); break;
      case 'F': p = put_fmt(p, end, "%Y-%m-%d", tm, &trunc); break;
      case 'c': p = put_fmt(p, end, "%a %b %e %H:%M:%S %Y", tm, &trunc); break;
      /* The zone, from the struct tm itself (localtime/gmtime fill both), as
         glibc does. busybox `date' printed a literal "%Z" before. */
      case 'Z': p = put_str(p, end, tm->tm_zone ? tm->tm_zone : "", &trunc); break;
      case 'z': { long off = tm->tm_gmtoff; int hh, mm;
                  if (p < end) *p++ = off < 0 ? '-' : '+'; else { trunc = 1; break; }
                  if (off < 0) off = -off;
                  hh = (int)(off / 3600); mm = (int)((off / 60) % 60);
                  p = put_num(p, end, hh, 2, &trunc);
                  if (!trunc) p = put_num(p, end, mm, 2, &trunc); } break;
      /* glibc: mktime() of the fields, in the local zone, NOT adjusted by
         tm_gmtoff. This was timegm while crtl's mktime was UTC; both read the
         zone now, so it is mktime, as glibc's is. */
      case 's': { struct tm c = *tm;
                  long long t = (long long)mktime(&c);
                  char tmp[24]; int n = 0, neg = t < 0;
                  unsigned long long u = neg ? (unsigned long long)(-t) : (unsigned long long)t;
                  do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
                  if (neg) tmp[n++] = '-';
                  while (n > 0 && !trunc) { if (p < end) *p++ = tmp[--n]; else trunc = 1; } } break;
      case 'H': p = put_num(p, end, tm->tm_hour, 2, &trunc); break;
      case 'I': { int h = tm->tm_hour % 12; if (!h) h = 12;
                  p = put_num(p, end, h, 2, &trunc); } break;
      case 'j': p = put_num(p, end, tm->tm_yday + 1, 3, &trunc); break;
      case 'm': p = put_num(p, end, tm->tm_mon + 1, 2, &trunc); break;
      case 'M': p = put_num(p, end, tm->tm_min, 2, &trunc); break;
      case 'p': p = put_str(p, end, tm->tm_hour < 12 ? "AM" : "PM", &trunc); break;
      case 'S': p = put_num(p, end, tm->tm_sec, 2, &trunc); break;
      case 'w': p = put_num(p, end, wd, 0, &trunc); break;
      case 'y': p = put_num(p, end, (tm->tm_year + 1900) % 100, 2, &trunc); break;
      case 'Y': p = put_num(p, end, tm->tm_year + 1900, 0, &trunc); break;
      case 'g': case 'G': case 'V': {
        int y, w = iso_week(tm, &y);
        if (*fmt == 'V') p = put_num(p, end, w, 2, &trunc);
        else if (*fmt == 'G') p = put_num(p, end, y, 0, &trunc);
        else p = put_num(p, end, y % 100, 2, &trunc);
        break;
      }
      case '-': case '_': case '^': case '#': case 'E': case 'O':
      case '0': case '1': case '2': case '3': case '4':
      case '5': case '6': case '7': case '8': case '9':
        p = put_flagged(p, end, &fmt, tm, &trunc);
        if (!*fmt) goto done;
        break;
      case '%': if (p < end) *p++ = '%'; else trunc = 1; break;
      case '\0': goto done;
      default: if (p < end) *p++ = '%'; else trunc = 1;
               if (!trunc) { if (p < end) *p++ = *fmt; else trunc = 1; }
               break;
    }
    if (trunc) break;
    fmt++;
  }
done:
  /* C99 7.23.3.5: when the result including the terminating null does not fit
     in `max`, return 0 — the array contents are then unspecified. Returning
     (p - s) handed the caller a TRUNCATED string with a plausible length, so
     `strftime(b, 4, "%Y", t)` looked like a successful 3-char year "200". */
  if (trunc) { *s = '\0'; return 0; }
  *p = '\0';
  return (size_t)(p - s);
}

/* gettimeofday lives in sys/time.c, which is where <sys/time.h> declares it and
   where the microsecond-precision PAL bridge (__pxx_realtime) is. A second,
   second-precision-only body used to sit here — tv_usec always 0 — and since
   this file includes <sys/time.h> both were compiled into the same TU, so which
   precision a caller got depended on pull order. Found by the C duplicate-
   definition warning (bug-c-string-h-compiles-stdlib-c-twice). */

/* --- strptime: parse a broken-down time from a string (POSIX). ------------ */

static int sp_ci_eq(char a, char b) {
  if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
  if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
  return a == b;
}

/* Match one of `names` (case-insensitive, prefix) at *sp; on success advance
   *sp past the match, store the 0-based index in *out, return 1. */
static int sp_match_name(const char **sp, const char *const *names, int n, int *out) {
  int i;
  for (i = 0; i < n; i++) {
    const char *s = *sp, *t = names[i];
    while (*t && sp_ci_eq(*s, *t)) { s++; t++; }
    if (*t == '\0') { *sp = s; *out = i; return 1; }
  }
  return 0;
}

/* A number of at most `maxw` digits between lo and hi, after blanks. A digit
   that would pass hi is left for what follows, as glibc does it. */
static int sp_num(const char **sp, int lo, int hi, int maxw, int *out) {
  const char *s = *sp;
  int v = 0;
  while (*s == ' ') s++;
  if (*s < '0' || *s > '9') return 0;
  do v = v * 10 + (*s++ - '0');
  while (--maxw > 0 && v * 10 <= hi && *s >= '0' && *s <= '9');
  if (v < lo || v > hi) return 0;
  *sp = s; *out = v; return 1;
}

/* What the conversions leave to be put together once the whole format has
   matched: %C and %y each say half of the year, %p may stand before %I, and
   the weekday and the day of the year follow from a date. */
struct sp_state {
  int cent, yy, pm, h12, xday, week;
  char wday, yday, mon, mday, uweek, wweek;
};

static const short sp_mdays[13] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365 };

/* days before month m (0..12) of tm's year */
static int sp_before(const struct tm *tm, int m) {
  int y = tm->tm_year + 1900;
  return sp_mdays[m] + (m > 1 && y % 4 == 0 && (y % 100 != 0 || y % 400 == 0));
}

/* the weekday of 1 January of tm's year */
static int sp_jan1(const struct tm *tm) {
  int y = tm->tm_year + 1899;
  int c = y >= 0 ? y / 100 : -((99 - y) / 100);
  int q = y >= 0 ? y / 4 : -((3 - y) / 4);
  int d = (c >= 0 ? c / 4 : -((3 - c) / 4));
  return (((y + q - c + d + 1) % 7) + 7) % 7;
}

/* month and day from the day of the year, those that were not given */
static void sp_from_yday(struct tm *tm, const struct sp_state *st) {
  int m = 0;
  while (m < 12 && sp_before(tm, m) <= tm->tm_yday) m++;
  if (m == 0) m = 1;
  if (!st->mon) tm->tm_mon = m - 1;
  if (!st->mday) tm->tm_mday = tm->tm_yday - sp_before(tm, m - 1) + 1;
}

static const char *sp_parse(const char *s, const char *fmt, struct tm *tm, struct sp_state *st);

/* %C alone is year C*100; %C with %y is C*100+y; %y alone pivots, 69..99 ->
   19xx and 00..68 -> 20xx. */
char *strptime(const char *s, const char *fmt, struct tm *tm) {
  struct sp_state st;
  const char *r;
  memset(&st, 0, sizeof st);
  st.cent = -1; st.yy = -1;
  r = sp_parse(s, fmt, tm, &st);
  if (!r) return 0;
  if (st.h12 && st.pm) tm->tm_hour += 12;
  if (st.cent >= 0)
    tm->tm_year = st.cent * 100 + (st.yy >= 0 ? st.yy : 0) - 1900;
  else if (st.yy >= 0)
    tm->tm_year = st.yy < 69 ? st.yy + 100 : st.yy;
  if (st.xday && !st.wday) {
    if (!(st.mon && st.mday) && st.yday) sp_from_yday(tm, &st);
    if ((unsigned)tm->tm_mon <= 11)
      tm->tm_wday = (((sp_jan1(tm) + sp_before(tm, tm->tm_mon) + tm->tm_mday - 1) % 7) + 7) % 7;
  }
  if (st.xday && !st.yday && (unsigned)tm->tm_mon <= 11)
    tm->tm_yday = sp_before(tm, tm->tm_mon) + tm->tm_mday - 1;
  if ((st.uweek || st.wweek) && st.wday) {
    int off = st.uweek ? 0 : 1;
    if (!st.yday)
      tm->tm_yday = (7 - (sp_jan1(tm) - off)) % 7 + (st.week - 1) * 7 + (tm->tm_wday - off + 7) % 7;
    if (!st.mday || !st.mon) sp_from_yday(tm, &st);
  }
  return (char *)r;
}

static const char *sp_parse(const char *s, const char *fmt, struct tm *tm, struct sp_state *st) {
  int v, idx;
  while (*fmt) {
    if (*fmt == ' ' || (*fmt >= '\t' && *fmt <= '\r')) {
      while (*s == ' ' || (*s >= '\t' && *s <= '\r')) s++;
      fmt++;
      continue;
    }
    if (*fmt != '%') {
      if (*s++ != *fmt++) return 0;
      continue;
    }
    fmt++;
    while (*fmt == '-' || *fmt == '_' || *fmt == '0' || *fmt == '^' || *fmt == '#') fmt++;
    if (*fmt == 'E' || *fmt == 'O') fmt++;
    switch (*fmt) {
      case 'a': case 'A':
        if (!sp_match_name(&s, wday_full, 7, &idx) &&
            !sp_match_name(&s, wday_abbr, 7, &idx)) return 0;
        tm->tm_wday = idx; st->wday = 1; break;
      case 'b': case 'B': case 'h':
        if (!sp_match_name(&s, mon_full, 12, &idx) &&
            !sp_match_name(&s, mon_abbr, 12, &idx)) return 0;
        tm->tm_mon = idx; st->mon = 1; st->xday = 1; break;
      case 'd': case 'e':
        if (!sp_num(&s, 1, 31, 2, &v)) return 0;
        tm->tm_mday = v; st->mday = 1; st->xday = 1; break;
      case 'H': case 'k':
        if (!sp_num(&s, 0, 23, 2, &v)) return 0;
        tm->tm_hour = v; st->h12 = 0; break;
      case 'I': case 'l':
        if (!sp_num(&s, 1, 12, 2, &v)) return 0;
        tm->tm_hour = v % 12; st->h12 = 1; break;
      case 'j':
        if (!sp_num(&s, 1, 366, 3, &v)) return 0;
        tm->tm_yday = v - 1; st->yday = 1; break;
      case 'm':
        if (!sp_num(&s, 1, 12, 2, &v)) return 0;
        tm->tm_mon = v - 1; st->mon = 1; st->xday = 1; break;
      case 'M': if (!sp_num(&s, 0, 59, 2, &v)) return 0; tm->tm_min = v; break;
      case 'S': if (!sp_num(&s, 0, 61, 2, &v)) return 0; tm->tm_sec = v; break;
      case 'y':
        if (!sp_num(&s, 0, 99, 2, &v)) return 0;
        st->yy = v; st->xday = 1; break;
      case 'C':
        if (!sp_num(&s, 0, 99, 2, &v)) return 0;
        st->cent = v; st->xday = 1; break;
      case 'Y':
        if (!sp_num(&s, 0, 9999, 4, &v)) return 0;
        tm->tm_year = v - 1900; st->cent = -1; st->yy = -1; st->xday = 1; break;
      case 'g': if (!sp_num(&s, 0, 99, 2, &v)) return 0; break;   /* read, not used */
      case 'G':
        if (*s < '0' || *s > '9') return 0;
        while (*s >= '0' && *s <= '9') s++;
        break;
      case 'V': if (!sp_num(&s, 0, 53, 2, &v)) return 0; break;
      case 'U': if (!sp_num(&s, 0, 53, 2, &v)) return 0; st->week = v; st->uweek = 1; break;
      case 'W': if (!sp_num(&s, 0, 53, 2, &v)) return 0; st->week = v; st->wweek = 1; break;
      case 'u': if (!sp_num(&s, 1, 7, 1, &v)) return 0; tm->tm_wday = v % 7; st->wday = 1; break;
      case 'w': if (!sp_num(&s, 0, 6, 1, &v)) return 0; tm->tm_wday = v; st->wday = 1; break;
      case 'p':
        if (!sp_ci_eq(s[0], 'a') && !sp_ci_eq(s[0], 'p')) return 0;
        if (!sp_ci_eq(s[1], 'm')) return 0;
        st->pm = sp_ci_eq(s[0], 'p'); s += 2; break;
      case 's': {
        long long t = 0;
        time_t tt;
        if (*s < '0' || *s > '9') return 0;
        while (*s >= '0' && *s <= '9') t = t * 10 + (*s++ - '0');
        tt = (time_t)t;
        if (!localtime_r(&tt, tm)) return 0;
        break;
      }
      case 'z': {   /* Z, or +hh, +hhmm, +hh:mm */
        int neg, n = 0;
        while (*s == ' ') s++;
        if (*s == 'Z') { s++; tm->tm_gmtoff = 0; break; }
        if (*s != '+' && *s != '-') return 0;
        neg = *s++ == '-';
        v = 0;
        while (n < 4 && *s >= '0' && *s <= '9') {
          v = v * 10 + (*s++ - '0');
          if (++n == 2 && *s == ':') s++;
        }
        if (n == 2) v *= 100;
        else if (n != 4 || v % 100 >= 60) return 0;
        tm->tm_gmtoff = (v / 100) * 3600 + (v % 100) * 60;
        if (neg) tm->tm_gmtoff = -tm->tm_gmtoff;
        break;
      }
      case 'Z':   /* a zone's name: read, not used */
        while (*s == ' ' || (*s >= '\t' && *s <= '\r')) s++;
        while (*s && *s != ' ' && !(*s >= '\t' && *s <= '\r')) s++;
        break;
      case 'c': s = sp_parse(s, "%a %b %e %H:%M:%S %Y", tm, st); if (!s) return 0; break;
      case 'r': s = sp_parse(s, "%I:%M:%S %p", tm, st); if (!s) return 0; break;
      case 'T': case 'X': s = sp_parse(s, "%H:%M:%S", tm, st); if (!s) return 0; break;
      case 'R': s = sp_parse(s, "%H:%M", tm, st); if (!s) return 0; break;
      case 'D': case 'x': s = sp_parse(s, "%m/%d/%y", tm, st); if (!s) return 0; break;
      case 'F': s = sp_parse(s, "%Y-%m-%d", tm, st); if (!s) return 0; break;
      case 'n': case 't':
        while (*s == ' ' || (*s >= '\t' && *s <= '\r')) s++;
        break;
      case '%': if (*s++ != '%') return 0; break;
      default: return 0;
    }
    fmt++;
  }
  return s;
}

/* clock_settime(2). busybox's coreutils/date.c calls it for `date -s'.
   Almost every call fails with EPERM and that is the correct answer, not a
   stub: only a privileged process may set the clock, and a caller must be able
   to tell "refused" from "not implemented". */
int clock_settime(int clk_id, const struct timespec *tp) {
  int rc;
  if (!tp) { errno = EFAULT; return -1; }
  rc = __pxx_clock_settime(clk_id, (long long)tp->tv_sec, (long long)tp->tv_nsec);
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

/* utimensat(2) and futimens(3). busybox's coreutils/touch.c is the consumer,
   and it is the applet that kept the userland at 79 rather than 80.
 *
 * ONE PATH, TWO SPELLINGS. futimens(fd, ts) IS utimensat(fd, NULL, ts, 0) --
 * the kernel defines it that way -- so there is no second implementation here
 * to drift, and a NULL path is not an error but the futimens form.
 *
 * A NULL `times' means "set both to now", which is the plain `touch file' case
 * and is spelled UTIME_NOW in both fields rather than by reading the clock:
 * asking the clock here would set a time that is already in the past, and two
 * files touched in one command would get different stamps.
 */
int utimensat(int dirfd, const char *path, const struct timespec times[2], int flags) {
  long long as, an, ms, mn;
  int rc;
  if (times) {
    as = (long long)times[0].tv_sec; an = (long long)times[0].tv_nsec;
    ms = (long long)times[1].tv_sec; mn = (long long)times[1].tv_nsec;
  } else {
    as = 0; an = UTIME_NOW;
    ms = 0; mn = UTIME_NOW;
  }
  rc = __pxx_utimensat(dirfd, path, as, an, ms, mn, flags);
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

int futimens(int fd, const struct timespec times[2]) {
  return utimensat(fd, 0, times, 0);
}

/* clock_getres(2). The kernel fills ITS timespec: two `long's from
   clock_getres where the target has it (x86-64, i386, aarch64, arm32 --
   the same layout as crtl's struct timespec there), two 64-bit fields from
   clock_getres_time64 where it is the only one (riscv32). Copied field by
   field either way, so neither layout is assumed to be crtl's. */
#include <sys/syscall.h>
#include <unistd.h>
int clock_getres(int clk_id, struct timespec *res)
{
  long r;
#if defined(SYS_clock_getres)
  struct { long s, ns; } k;
  r = syscall(SYS_clock_getres, (long)clk_id, (long)&k);
#elif defined(SYS_clock_getres_time64)
  struct { long long s, ns; } k;
  r = syscall(SYS_clock_getres_time64, (long)clk_id, (long)&k);
#else
  struct { long s, ns; } k;
  k.s = 0; k.ns = 0;
  errno = ENOSYS;
  r = -1;
#endif
  if (r != 0) return -1;
  if (res) { res->tv_sec = (long)k.s; res->tv_nsec = (long)k.ns; }
  return 0;
}

/* SIGEV_THREAD timers. The kernel has no such notification: as glibc, a
   helper thread waits for the timer's signal (SIGEV_THREAD_ID aimed at it)
   and calls the function. The thread half lives in pthread.c, which sets
   this hook from a constructor, so a program that never includes
   <pthread.h> does not pull threads in and still gets ENOTSUP. Such a
   timer's id is CRTL_TT_TAG | slot; __crtl_tt_kid maps the slot to the
   kernel's id, so the other timer_* calls work on both kinds.
   umbrella-rainyday-user-unit-tests-built-by-pxx */
#define CRTL_TT_TAG   0x40000000L
#define CRTL_TT_SLOTS 256
int __crtl_tt_kid[CRTL_TT_SLOTS];
int (*__crtl_tt_create_hook)(clockid_t clk, struct sigevent *sevp, int *slot);
void (*__crtl_tt_delete_hook)(int slot);

static long crtl_tt_kernel_id(timer_t t)
{
  long v = (long)(intptr_t)t;
  if ((v & CRTL_TT_TAG) && (v & ~CRTL_TT_TAG) < CRTL_TT_SLOTS)
    return __crtl_tt_kid[v & ~CRTL_TT_TAG];
  return v;
}

int timer_create(clockid_t clk, struct sigevent *sevp, timer_t *timerid)
{
#ifdef SYS_timer_create
  int kid = -1;
  long r;
  if (sevp && sevp->sigev_notify == SIGEV_THREAD) {
    int slot;
    if (!__crtl_tt_create_hook) { errno = ENOTSUP; return -1; }
    if (__crtl_tt_create_hook(clk, sevp, &slot) < 0) return -1;
    *timerid = (timer_t)(intptr_t)(CRTL_TT_TAG | slot);
    return 0;
  }
  r = syscall(SYS_timer_create, (long)clk, sevp, &kid);
  if (r < 0) return -1;
  *timerid = (timer_t)(intptr_t)kid;
  return 0;
#else
  (void)clk; (void)sevp; (void)timerid; errno = ENOSYS; return -1;
#endif
}

int timer_settime(timer_t timerid, int flags, const struct itimerspec *new_value, struct itimerspec *old_value)
{
#ifdef SYS_timer_settime
  return (int)syscall(SYS_timer_settime, crtl_tt_kernel_id(timerid), (long)flags, new_value, old_value);
#else
  (void)timerid; (void)flags; (void)new_value; (void)old_value; errno = ENOSYS; return -1;
#endif
}

int timer_gettime(timer_t timerid, struct itimerspec *curr_value)
{
#ifdef SYS_timer_gettime
  return (int)syscall(SYS_timer_gettime, crtl_tt_kernel_id(timerid), curr_value);
#else
  (void)timerid; (void)curr_value; errno = ENOSYS; return -1;
#endif
}

int timer_getoverrun(timer_t timerid)
{
#ifdef SYS_timer_getoverrun
  return (int)syscall(SYS_timer_getoverrun, crtl_tt_kernel_id(timerid));
#else
  (void)timerid; errno = ENOSYS; return -1;
#endif
}

int timer_delete(timer_t timerid)
{
#ifdef SYS_timer_delete
  long v = (long)(intptr_t)timerid;
  if ((v & CRTL_TT_TAG) && (v & ~CRTL_TT_TAG) < CRTL_TT_SLOTS) {
    int slot = (int)(v & ~CRTL_TT_TAG);
    long r = syscall(SYS_timer_delete, (long)__crtl_tt_kid[slot]);
    if (r == 0 && __crtl_tt_delete_hook) __crtl_tt_delete_hook(slot);
    return (int)r;
  }
  return (int)syscall(SYS_timer_delete, v);
#else
  (void)timerid; errno = ENOSYS; return -1;
#endif
}

/* clock_getcpuclockid(3), as glibc: MAKE_PROCESS_CPUCLOCK(pid, CPUCLOCK_SCHED),
   checked with clock_getres. umbrella-rainyday-user-unit-tests-built-by-pxx */
int clock_getcpuclockid(int pid, clockid_t *clk)
{
  struct timespec ts;
  clockid_t c = (clockid_t)(((unsigned int)~pid << 3) | 2);
  if (pid == 0) { *clk = 2; return 0; }        /* CLOCK_PROCESS_CPUTIME_ID */
  if (clock_getres(c, &ts) != 0) return errno == EINVAL ? 3 : errno;   /* ESRCH */
  *clk = c;
  return 0;
}

time_t timelocal(struct tm *tm) { return mktime(tm); }

int dysize(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0) ? 366 : 365; }
