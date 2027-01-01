/* SPDX-License-Identifier: Zlib */
/*
 * C runtime: signal — sigset bit-ops, sigprocmask/sigtimedwait, and, since
 * 2026-09-04, REAL handler registration: signal(), sigaction() and raise()
 * install through __pxx_c_signal (lib/rtl/pxxcio.pas) onto the compiler's own
 * signal runtime, so a handler actually fires.
 *
 * They used to be link-only stubs RETURNING 0, which is what made it a bug
 * rather than a gap: a caller that checked the documented error path found
 * none, ran on with the kernel's default disposition, and was killed by the
 * first signal it had written a handler for, far from the call that reported
 * success (bug-b-crtl-signal-and-sigaction-report-success-and-install-nothing).
 *
 * SA_SIGINFO IS HONOURED: the dispatch stub parks the kernel's siginfo_t and
 * ucontext_t pointers, and the runtime's C trampoline calls such a handler as
 * h(sig, info, ctx) (feature-a-crtl-sigaction-cannot-honour-sa-siginfo; it
 * was refused with EINVAL until the thread block had a slot for the
 * pointer). WHAT IS STILL NOT HONOURED IS REFUSED, NOT IGNORED: sa_mask (no
 * per-handler mask is installed). sigaltstack
 * is still a stub. Each says so at its own definition.
 */

#include <signal.h>
#include <errno.h>
#include <stddef.h>   /* size_t */
#include <string.h>   /* memset (sigqueue) */
#include <time.h>
#include <unistd.h>       /* getpid, syscall (pthread_kill) */
#include <sys/syscall.h>

extern int __pxx_kill(int pid, int sig);
extern int __pxx_sigprocmask(int how, void *set, void *oldset, int setSize);
extern int __pxx_sigtimedwait(void *set, int setSize, int sec, int nsec);
extern int __pxx_c_signal(int sig, void *handler);
extern int __pxx_c_sigaction(int sig, void *handler, int siginfo);
extern int __pxx_c_sigflags(int sig, int flags_on, int flags_off);
extern int __pxx_getpid(void);

/* 65, not 64: the array is indexed BY SIGNAL NUMBER, so slot 64 must exist and
   slot 0 is deliberately unused. Sizing it 64 would put SIGRTMAX one past the
   end -- the off-by-one that a `sig <= 64' bound reads as correct. */
#define __PXX_NSIG 65

#define __SIGSET_NWORDS 16
#define __SIGSET_WORDBITS (8 * (int)sizeof(unsigned long))

int sigemptyset(sigset_t *set) {
  int i;
  for (i = 0; i < __SIGSET_NWORDS; i++) set->__val[i] = 0;
  return 0;
}

int sigfillset(sigset_t *set) {
  int i;
  for (i = 0; i < __SIGSET_NWORDS; i++) set->__val[i] = ~0UL;
  return 0;
}

int sigaddset(sigset_t *set, int sig) {
  if (sig < 1) return -1;
  set->__val[(sig - 1) / __SIGSET_WORDBITS] |= 1UL << ((sig - 1) % __SIGSET_WORDBITS);
  return 0;
}

int sigdelset(sigset_t *set, int sig) {
  if (sig < 1) return -1;
  set->__val[(sig - 1) / __SIGSET_WORDBITS] &= ~(1UL << ((sig - 1) % __SIGSET_WORDBITS));
  return 0;
}

int sigismember(const sigset_t *set, int sig) {
  if (sig < 1) return -1;
  return (set->__val[(sig - 1) / __SIGSET_WORDBITS] >> ((sig - 1) % __SIGSET_WORDBITS)) & 1;
}

/* The C-side table exists for ONE reason: signal() and sigaction() must report
   the PREVIOUS disposition, and the bridge does not carry one back. Keeping it
   here rather than widening the bridge keeps the Pascal side to "install this"
   and leaves the C contract in the C file. */
static __sighandler_t __pxx_prev[__PXX_NSIG];
static unsigned char __pxx_prev_info[__PXX_NSIG];   /* installed with SA_SIGINFO */
static int __pxx_prev_flags[__PXX_NSIG];            /* the caller's sa_flags, for oact */

/* The signal runtime installs every handler SA_ONSTACK|SA_RESTART (Pascal's
   stack-overflow SIGSEGV needs the alt stack). A C handler gets the flags its
   caller asked for instead, as with glibc: SA_ONSTACK and SA_RESTART only if
   requested, SA_NODEFER if requested. A handler that runs on the alt stack
   when it did not ask to sees an sp outside its thread's stack -- micropython's
   thread GC scans [sp, stack top) from its SIGUSR1 handler and crashed -- and
   one installed without SA_RESTART must see EINTR.
   bug-crtl-sigaction-ignores-sa-flags-so-every-handler-runs-on-the-alt-stack-with-sa-restart
   -ENOSYS (no signal runtime, or a kernel where the PAL keeps the runtime's
   flags) is not an error: the handler is installed. */
static int __pxx_apply_flags(int sig, __sighandler_t h, int flags) {
  int rc;
  if (h == SIG_DFL || h == SIG_IGN) return 0;
  rc = __pxx_c_sigflags(sig, flags & SA_NODEFER,
                        (SA_ONSTACK | SA_RESTART | SA_NODEFER) & ~flags);
  if (rc == -38) return 0;
  return rc;
}

__sighandler_t signal(int sig, __sighandler_t func) {
  __sighandler_t prev;
  int rc;
  if (sig < 1 || sig >= __PXX_NSIG) { errno = EINVAL; return SIG_ERR; }
  prev = __pxx_prev[sig];
  rc = __pxx_c_signal(sig, (void *)func);
  if (rc < 0) { errno = -rc; return SIG_ERR; }
  /* glibc's signal() is BSD's: SA_RESTART, on the thread's own stack */
  rc = __pxx_apply_flags(sig, func, SA_RESTART);
  if (rc < 0) { errno = -rc; return SIG_ERR; }
  __pxx_prev[sig] = func;
  __pxx_prev_info[sig] = 0;
  __pxx_prev_flags[sig] = SA_RESTART;
  return prev;
}

/* raise(3) is kill(getpid(), sig) and nothing more -- but it used to `return 0'
   without sending anything, so a program that raised a signal it had handled
   saw its handler not run and its own return value say fine. */
int raise(int sig) {
  return kill(__pxx_getpid(), sig);
}

/* THE KERNEL'S SIGSET IS EIGHT BYTES, NOT sizeof(sigset_t). _NSIG is 64 on
   every Linux architecture, so rt_sigprocmask takes a size of 8 and REJECTS
   anything else with EINVAL. crtl's sigset_t is deliberately wider (16 words,
   glibc-shaped) so that a program's `sigset_t' is layout-compatible with the
   one it might have been compiled against elsewhere; the low eight bytes hold
   signals 1..64 in exactly the kernel's bit order, on 32- and 64-bit alike,
   because both spell the bit as (sig-1) counted from __val[0]. So the pointer
   handed to the kernel is &set->__val[0] and the size is the constant below --
   passing sizeof(sigset_t) makes every call fail. */
#define PXX_KERNEL_SIGSETSIZE 8

/* sigprocmask IS REAL, unlike its neighbours above, and the difference is
   worth stating: BLOCKING a signal needs no handler and no return trampoline,
   which is the part this runtime cannot yet do. A blocked signal simply stays
   pending, and sigtimedwait below collects it -- that pair is how busybox's
   init waits for SIGCHLD without ever installing a handler, and it is why
   these two are implemented while sigaction is still a no-op. */
/* The setxid broadcast's signal (src/pthread.c) cannot be blocked once a
   program has threads, as glibc keeps its SIGSETXID: a thread that blocked
   it would never change its credentials, and setuid would wait for it.
   __crtl_setxid_hook is set only when pthread.c is linked in. */
extern long (*__crtl_setxid_hook)(long nr, long a, long b, long c);
#define CRTL_SETXID_SIG 63

int sigprocmask(int how, const sigset_t *set, sigset_t *oldset) {
  int rc;
  sigset_t copy;
  if (set && how != SIG_UNBLOCK && __crtl_setxid_hook &&
      sigismember(set, CRTL_SETXID_SIG) == 1) {
    copy = *set;
    sigdelset(&copy, CRTL_SETXID_SIG);
    set = &copy;
  }
  if (oldset) sigemptyset(oldset);
  rc = __pxx_sigprocmask(how,
                         set ? (void *)&((sigset_t *)set)->__val[0] : 0,
                         oldset ? (void *)&oldset->__val[0] : 0,
                         PXX_KERNEL_SIGSETSIZE);
  if (rc < 0) { errno = -rc; return -1; }
  return 0;
}

int pthread_sigmask(int how, const sigset_t *set, sigset_t *oldset) {
  int e = errno, r = sigprocmask(how, set, oldset) == 0 ? 0 : errno;
  errno = e;
  return r;
}

/* sigtimedwait(2): wait for one of `set' to become pending, up to `timeout'.

   Where the target has rt_sigtimedwait, `info' is the kernel's own siginfo
   (checked field by field against gcc: row c_swinfo26). The PAL fallback
   below sets only si_signo.

   A NULL timeout blocks forever, which the PAL spells as a negative seconds
   rather than a second pointer argument. Returns the signal number, or -1 with
   EAGAIN on timeout. */
int sigtimedwait(const sigset_t *set, siginfo_t *info,
                 const struct timespec *timeout) {
  int rc;
  if (!set) { errno = EINVAL; return -1; }
#ifdef SYS_rt_sigtimedwait
  /* The kernel's call, so `info' is filled (it was ignored: Rainyday's
     sigtest read si_signo out of an untouched siginfo_t). crtl's timespec
     is two longs, the kernel's own layout on every Linux target.
     umbrella-rainyday-user-unit-tests-built-by-pxx */
  return (int)syscall(SYS_rt_sigtimedwait, (long)set, (long)info, (long)timeout,
                      (long)PXX_KERNEL_SIGSETSIZE);
#endif
  if (info) { memset(info, 0, sizeof *info); }
  if (timeout)
    rc = __pxx_sigtimedwait((void *)&((sigset_t *)set)->__val[0],
                            PXX_KERNEL_SIGSETSIZE,
                            (int)timeout->tv_sec, (int)timeout->tv_nsec);
  else
    rc = __pxx_sigtimedwait((void *)&((sigset_t *)set)->__val[0],
                            PXX_KERNEL_SIGSETSIZE, -1, 0);
  if (rc < 0) { errno = -rc; return -1; }
  if (info) info->si_signo = rc;
  return rc;
}

/* sigwait(3) is sigtimedwait with no timeout, and it reports through *sig with
   a POSITIVE errno return rather than -1/errno -- a different convention in
   the same family, which is why it is spelled out rather than aliased. */
/* sigwaitinfo(2): sigtimedwait with no timeout, as glibc. */
int sigwaitinfo(const sigset_t *set, siginfo_t *info) {
  return sigtimedwait(set, info, 0);
}

int sigwait(const sigset_t *set, int *sig) {
  int rc = sigtimedwait(set, 0, 0);
  if (rc < 0) return errno;
  if (sig) *sig = rc;
  return 0;
}

/* sigaction(2).

   SA_SIGINFO: the handler is called as h(sig, info, ctx) with the kernel's own
   siginfo_t and ucontext_t, which the dispatch stub parks. It was refused with
   EINVAL until the thread block had a slot for the siginfo pointer: calling a
   three-argument handler with one argument hands it two garbage pointers.

   sa_mask is NOT installed: no signals are blocked for the duration of the
   handler. That is a real divergence from POSIX and it is recorded rather than
   hidden -- a non-empty sa_mask does not refuse, because refusing would reject
   the majority of real callers (busybox fills sa_mask routinely) over a
   property most of them do not depend on. SA_ONSTACK, SA_RESTART and
   SA_NODEFER are applied as asked (__pxx_apply_flags). SA_RESETHAND and
   SA_NOCLDSTOP are accepted and not acted on. */
int sigaction(int sig, const struct sigaction *act, struct sigaction *oact) {
  __sighandler_t prev;
  int rc;
  if (sig < 1 || sig >= __PXX_NSIG) { errno = EINVAL; return -1; }
  prev = __pxx_prev[sig];
  if (oact) {
    oact->sa_handler = prev;          /* sa_sigaction is the same storage */
    sigemptyset(&oact->sa_mask);
    oact->sa_flags = __pxx_prev_flags[sig] | (__pxx_prev_info[sig] ? SA_SIGINFO : 0);
    oact->sa_restorer = 0;
  }
  if (!act) return 0;                 /* query-only, and oact is already filled */
  rc = __pxx_c_sigaction(sig, (void *)act->sa_handler, (act->sa_flags & SA_SIGINFO) != 0);
  if (rc < 0) { errno = -rc; return -1; }
  rc = __pxx_apply_flags(sig, act->sa_handler, act->sa_flags);
  if (rc < 0) { errno = -rc; return -1; }
  __pxx_prev[sig] = act->sa_handler;
  __pxx_prev_info[sig] = (act->sa_flags & SA_SIGINFO) != 0;
  __pxx_prev_flags[sig] = act->sa_flags & (SA_ONSTACK | SA_RESTART | SA_NODEFER | SA_NOCLDSTOP);
  return 0;
}

/* sigaltstack(2), passed through. It was a stub answering 0 with nothing
   done. pxx's signal runtime registers its OWN alternate stack (for
   stack-overflow handling) at a handler install, but on x86-64 only when
   the thread has none, so a program's own stack is kept. Threads the
   runtime starts get one too, so they do not begin with SS_DISABLE
   (bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets).
   umbrella-rainyday-user-unit-tests-built-by-pxx */
int sigaltstack(const stack_t *ss, stack_t *oss) {
#ifdef SYS_sigaltstack
  return (int)syscall(SYS_sigaltstack, (long)ss, (long)oss);
#else
  (void)ss; (void)oss;
  errno = ENOSYS;
  return -1;
#endif
}

/* sigsuspend(2): swap in `mask' and sleep until a signal's handler has run,
   then restore the old mask -- rt_sigsuspend does all three atomically, which
   is the point (a sigprocmask + pause pair loses a signal that lands between
   them). Like glibc's it always returns -1, with EINTR after a handler.
   It answered ENOSYS while sigaction installed nothing; sigaction is real now,
   and mksh waits for every child here (jobs.c j_waitj), so the ENOSYS made it
   spin forever on the first external command. Kernel sigset size: see
   PXX_KERNEL_SIGSETSIZE above. */
int sigsuspend(const sigset_t *mask) {
#ifdef SYS_rt_sigsuspend
  if (!mask) { errno = EFAULT; return -1; }
  return (int)syscall(SYS_rt_sigsuspend, (long)&((sigset_t *)mask)->__val[0],
                      (long)PXX_KERNEL_SIGSETSIZE, 0L, 0L, 0L, 0L);
#else
  (void)mask;
  errno = ENOSYS;
  return -1;
#endif
}

/* sigpending(2): the signals blocked and pending for this thread, through
   rt_sigpending with the kernel's sigset size (as sigsuspend above). Rainyday
   user/rtsigtest.c. bug-crtl-sigpending-missing-and-isatty-leaves-errno */
int sigpending(sigset_t *set) {
#ifdef SYS_rt_sigpending
  if (!set) { errno = EFAULT; return -1; }
  memset(set, 0, sizeof *set);
  long r = syscall(SYS_rt_sigpending, (long)&set->__val[0], (long)PXX_KERNEL_SIGSETSIZE,
                   0L, 0L, 0L, 0L);
  return r < 0 ? -1 : 0;
#else
  (void)set;
  errno = ENOSYS;
  return -1;
#endif
}

/* kill: send a signal. Returns 0 or -1 with errno, like the C contract. */
int kill(int pid, int sig) {
  int r = __pxx_kill(pid, sig);
  if (r < 0) { errno = -r; return -1; }
  return 0;
}

/* sigqueue(3): rt_sigqueueinfo with the siginfo glibc fills: SI_QUEUE from
   this process and user, carrying the value. */
int sigqueue(int pid, int sig, const union sigval value) {
#ifdef SYS_rt_sigqueueinfo
  siginfo_t info;
  memset(&info, 0, sizeof info);
  info.si_signo = sig;
  info.si_code = SI_QUEUE;
  info.si_pid = getpid();
  info.si_uid = getuid();
  info.si_value = value;
  return (int)syscall(SYS_rt_sigqueueinfo, (long)pid, (long)sig, &info);
#else
  (void)pid; (void)sig; (void)value;
  errno = ENOSYS;
  return -1;
#endif
}

/* killpg(3): a signal to every process in group pgrp, which is kill(-pgrp)
   -- glibc's own definition, EINVAL for a negative group included (kill
   would read that as a single pid). mksh's job control. */
int killpg(int pgrp, int sig) {
  if (pgrp < 0) { errno = EINVAL; return -1; }
  return kill(-pgrp, sig);
}

/* pthread_kill(3): a pxx pthread_t IS the kernel tid (PalThreadSelf is
   SYS_gettid), so this is tgkill(getpid(), tid, sig), which is what glibc's
   comes down to. Like every pthread_* call it returns the error number rather
   than setting errno. Was missing under --threadsafe ("call to undeclared
   function: pthread_kill"; Nilix's userland). */
int pthread_kill(long thread, int sig) {
#ifdef SYS_tgkill
  long r;
  int saved = errno;
  r = syscall(SYS_tgkill, (long)getpid(), thread, (long)sig, 0L, 0L, 0L);
  if (r < 0) { r = errno; errno = saved; return (int)r; }
  return 0;
#else
  (void)thread; (void)sig;
  return ENOSYS;
#endif
}

/* strsignal() lived here and now lives in string.c, beside the header that
 * declares it. tools/crtl_reachability.py is what moved it: a program that
 * includes only <string.h> auto-pulls crtl/src/string.c, never this file, so
 * the declaration was reachable and the definition was not -- and the failure
 * is silent, because the link then resolves strsignal from the SYSTEM libc.
 * It needs nothing from this file: the table is indexed by signal NUMBER and
 * names no SIG* constant, which is why the move costs no include. */

/* sigisemptyset(3), GNU. 1 for empty, 0 for not, never -1 -- there is no error
 * return at all, so a caller cannot distinguish "empty" from "failed" and must
 * not try. busybox shell/hush.c relies on that at four sites.
 *
 * It walks the WHOLE __val array rather than the first word. sigset_t here is
 * sixteen unsigned longs and Linux uses only the first one or two, so reading
 * one word gives the right answer today on every target and would keep giving
 * it after a signal above 64 was ever set -- a test that passes for the wrong
 * reason. The loop costs nothing and cannot go stale.
 */
int sigisemptyset(const sigset_t *set)
{
  size_t i;
  if (!set) { errno = EINVAL; return 0; }
  for (i = 0; i < sizeof(set->__val) / sizeof(set->__val[0]); i++)
    if (set->__val[i] != 0UL) return 0;
  return 1;
}

int sigandset(sigset_t *dest, const sigset_t *a, const sigset_t *b)
{
  size_t i;
  for (i = 0; i < sizeof(dest->__val) / sizeof(dest->__val[0]); i++) dest->__val[i] = a->__val[i] & b->__val[i];
  return 0;
}

int sigorset(sigset_t *dest, const sigset_t *a, const sigset_t *b)
{
  size_t i;
  for (i = 0; i < sizeof(dest->__val) / sizeof(dest->__val[0]); i++) dest->__val[i] = a->__val[i] | b->__val[i];
  return 0;
}

int siginterrupt(int sig, int flag)
{
  struct sigaction sa;
  if (sigaction(sig, 0, &sa) < 0) return -1;
  if (flag) sa.sa_flags &= ~SA_RESTART; else sa.sa_flags |= SA_RESTART;
  return sigaction(sig, &sa, 0);
}

static int __crtl_sigmask1(int how, int sig)
{
  sigset_t s;
  sigemptyset(&s);
  if (sigaddset(&s, sig) < 0) return -1;
  return sigprocmask(how, &s, 0);
}
int sighold(int sig) { return __crtl_sigmask1(SIG_BLOCK, sig); }
int sigrelse(int sig) { return __crtl_sigmask1(SIG_UNBLOCK, sig); }

int sigignore(int sig)
{
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = SIG_IGN;
  return sigaction(sig, &sa, 0);
}

void psignal(int sig, const char *s)
{
  if (s && *s) fprintf(stderr, "%s: %s\n", s, strsignal(sig));
  else fprintf(stderr, "%s\n", strsignal(sig));
}
