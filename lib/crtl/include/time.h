/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_TIME_H
#define PXX_CRTL_TIME_H 1

#include <stddef.h>     /* size_t, NULL */
#include <sys/_types.h>  /* __time_t -- the ONE definition, see below */

/* Wall-clock seconds since the Unix epoch.

   This said `typedef long long time_t` and claimed "64-bit on every pxx target
   so the 2038 problem never appears". It was NOT delivering that, and had not
   been: <sys/types.h> says `typedef __time_t time_t` with __time_t == long, so
   time_t had TWO conflicting definitions in crtl. Including <time.h> auto-pulls
   crtl/src/time.c (CPAutoPullCrtlImpl), which reaches <sys/types.h>, and the
   frontend takes the LAST of two conflicting typedefs without a diagnostic --
   gcc rejects that outright. MEASURED with <time.h> as the only include:
   sizeof(time_t) is 4 on i386 and 8 on x86-64, i.e. `long`, which is what
   glibc says and the opposite of what this comment promised.

   Two definitions is the defect regardless of which width is right, because
   the width then depends on what else a TU happened to pull -- two objects in
   one program could disagree about a struct. Collapsed onto __time_t, which
   is the width that was already being delivered, so this changes nothing
   observable and makes the header true.

   `long` is also the only self-consistent choice today: `struct timespec`
   below has `long tv_sec`, so a 64-bit time_t at ILP32 would disagree with the
   crtl struct that carries a time in the same header.

   Y2038 at ILP32 is therefore real and NOT fixed here -- it rides with
   feature-a-crtl-is-not-large-file-safe-at-ilp32, which is the same class of
   change (glibc spells it _TIME_BITS=64 and it needs the *64 syscalls).
   The silent conflicting-typedef acceptance is
   bug-c-the-frontend-takes-the-last-of-two-conflicting-typedefs-silently. */
typedef __time_t time_t;
/* `long', matching glibc/Linux, NOT `long long'. This is an ABI fact rather
   than a preference: `struct tms' is filled by the KERNEL with four
   target-word-sized clock_t, and real code indexes it by byte offset and reads
   through a clock_t pointer -- busybox's ash does exactly that
   (`*(clock_t *)((char *)&buf + offset)'). A clock_t wider than the member
   reads two fields as one, silently, on every 32-bit target. It was
   `long long' here, which is the same width on x86-64 and aarch64 and wrong on
   i386, arm32, riscv32 and xtensa -- the shape that passes where you test. */
typedef long clock_t;

/* clock() reports process CPU time in these units (see lib/crtl/src/time.c). */
#define CLOCKS_PER_SEC 1000000L

struct tm {
  int tm_sec;    /* 0..60 (leap second) */
  int tm_min;    /* 0..59 */
  int tm_hour;   /* 0..23 */
  int tm_mday;   /* 1..31 */
  int tm_mon;    /* 0..11 */
  int tm_year;   /* years since 1900 */
  int tm_wday;   /* 0..6, Sunday = 0 */
  int tm_yday;   /* 0..365 */
  int tm_isdst;  /* daylight-saving flag, from the TZif zone for localtime */
  /* The two BSD/glibc extensions, in glibc's order and width, so code that
     reads them (quickjs's Date) compiles and a struct tm has glibc's size. */
  long tm_gmtoff;        /* seconds east of UTC */
  const char *tm_zone;   /* zone abbreviation ("UTC", "CEST", ...) */
};

struct timespec {
  long tv_sec;
  long tv_nsec;
};

#define CLOCK_REALTIME  0
#define CLOCK_MONOTONIC 1
/* The rest of the family, transcribed from this box's
   /usr/include/x86_64-linux-gnu/bits/time.h (lines 46-66). These are the
   KERNEL's clockid_t numbers and are the same on every Linux architecture pxx
   targets, so unlike the tty ioctls they need no per-arch fork.

   Note 10 is deliberately absent -- the kernel skips it (CLOCK_SGI_CYCLE was
   removed) and glibc skips it too; a contiguous-looking gap here is correct.

   Found attempting busybox at 394 applets: miscutils/seedrng.c:211 calls
   clock_gettime(CLOCK_BOOTTIME, ...) to mix uptime into the seed. Before
   `a157e88ee' that read clock_gettime(0, ...) -- CLOCK_REALTIME -- so the two
   timestamps it hashes were the same clock read twice. */
#define CLOCK_PROCESS_CPUTIME_ID 2
#define CLOCK_THREAD_CPUTIME_ID  3
#define CLOCK_MONOTONIC_RAW      4
#define CLOCK_REALTIME_COARSE    5
#define CLOCK_MONOTONIC_COARSE   6
#define CLOCK_BOOTTIME           7
#define CLOCK_REALTIME_ALARM     8
#define CLOCK_BOOTTIME_ALARM     9
#define CLOCK_TAI                11

/* The C name `time` collides case-insensitively with sysutils' Pascal `Time`
   when the RTL is linked next to crtl, and cfront's FindProc spans both
   namespaces — so `time(NULL)` bound to the Pascal function (no parameters,
   Double result) and any C unit that read the clock crashed as soon as the
   program also used sysutils (bug-c-unit-crashes-when-sysutils-is-used).
   Same cure as exp/Exp in math.h: the implementation lives under __crtl_time
   and C callers reach it through a FUNCTION-LIKE macro, so variables and
   struct fields named `time` are untouched. */
#ifdef __PXX_SYSTEM_TIME__
/* the system-library path: the host libc's time(), under its own name (no
   libc exports __crtl_time; wlroots' xwayland/server.c). bug-c-system-libs-objects-import-crtl-only-names */
extern time_t time(time_t *t);
#else
extern time_t __crtl_time(time_t *t);
#define time(t) __crtl_time(t)
#endif
clock_t clock(void);
int nanosleep(const struct timespec *req, struct timespec *rem);
#ifndef __pxx_clockid_t_defined
#define __pxx_clockid_t_defined
typedef int clockid_t;
#endif
#define TIMER_ABSTIME 1
/* clock_nanosleep(2): returns the error number, not -1 */
int clock_nanosleep(clockid_t clk, int flags, const struct timespec *req, struct timespec *rem);
int clock_gettime(int clk_id, struct timespec *tp);
/* clock_getres(2): the clock's resolution. Xorg reads it to decide whether
   CLOCK_MONOTONIC_COARSE is fine-grained enough (os/utils.c). */
int clock_getres(int clk_id, struct timespec *res);
/* clock_getcpuclockid(3): the CPU-time clock of process pid (0 = this one),
   the kernel's encoding ((~pid << 3) | CPUCLOCK_SCHED); ESRCH for no such
   process. Returns the error number. umbrella-rainyday-user-unit-tests-built-by-pxx */
int clock_getcpuclockid(int pid, clockid_t *clk);
/* C11 timespec_get: TIME_UTC is the realtime clock; returns base, or 0 */
#define TIME_UTC 1
int timespec_get(struct timespec *ts, int base);
/* Privileged: expect EPERM unless the caller is root. */
int clock_settime(int clk_id, const struct timespec *tp);

/* utimensat(2) / futimens(3). The two nanosecond fields also carry two magic
   values instead of a time: UTIME_NOW means "now" and UTIME_OMIT means "leave
   this one alone", which is how `touch -a' and `touch -m' work at all. */
#define UTIME_NOW   ((1L << 30) - 1L)
#define UTIME_OMIT  ((1L << 30) - 2L)
int utimensat(int dirfd, const char *path, const struct timespec times[2], int flags);
int futimens(int fd, const struct timespec times[2]);
double difftime(time_t end, time_t beginning);
time_t mktime(struct tm *tm);
struct tm *gmtime(const time_t *timer);
struct tm *localtime(const time_t *timer);
struct tm *gmtime_r(const time_t *timer, struct tm *result);
struct tm *localtime_r(const time_t *timer, struct tm *result);
size_t strftime(char *s, size_t max, const char *fmt, const struct tm *tm);
char *strptime(const char *s, const char *fmt, struct tm *tm);
time_t timegm(struct tm *tm);
time_t timelocal(struct tm *tm);
int dysize(int year);
char *asctime(const struct tm *tm);
char *asctime_r(const struct tm *tm, char *buf);
char *ctime(const time_t *timer);
char *ctime_r(const time_t *timer, char *buf);

/* tzset(3) and the three globals POSIX has it publish. busybox calls tzset()
   at the top of eight translation units, so this is not one applet's need.

   `timezone' is seconds WEST of UTC for STANDARD time -- the NEGATION of the
   offset a TZif file stores, and the sign is the part that goes wrong quietly:
   Europe/Amsterdam is utoff +3600 and timezone -3600, and swapping them is a
   two-hour error that still prints a plausible clock.

   `tzname' and `daylight' describe the ZONE and not the instant: tzname[1] is
   the DST abbreviation whether or not DST is in effect today, and daylight is
   1 for a zone that has summer time at all. */
extern char *tzname[2];
extern long timezone;
extern int daylight;
void tzset(void);

/* POSIX per-process timers (systemd's lock-util.c). timer_t is glibc's
   void *, carrying the KERNEL's timer id; SIGEV_SIGNAL, SIGEV_NONE and
   SIGEV_THREAD_ID go straight to the kernel, SIGEV_THREAD (which needs a
   helper thread) fails with ENOTSUP. feature-crtl-systemd-tail-batch-2 */
#ifndef __pxx_timer_t_defined
#define __pxx_timer_t_defined
typedef void *timer_t;
#endif
#ifndef __pxx_itimerspec_defined
#define __pxx_itimerspec_defined
struct itimerspec {
  struct timespec it_interval;
  struct timespec it_value;
};
#endif
#ifndef TIMER_ABSTIME
#define TIMER_ABSTIME 1
#endif
struct sigevent;
int timer_create(clockid_t clk, struct sigevent *sevp, timer_t *timerid);
int timer_settime(timer_t timerid, int flags, const struct itimerspec *new_value, struct itimerspec *old_value);
int timer_gettime(timer_t timerid, struct itimerspec *curr_value);
int timer_getoverrun(timer_t timerid);
int timer_delete(timer_t timerid);

#endif
