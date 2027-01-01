/* SPDX-License-Identifier: Zlib */
#ifndef PXX_CRTL_SIGNAL_H
#define PXX_CRTL_SIGNAL_H 1

#include <time.h>   /* struct timespec, for sigtimedwait */

typedef int sig_atomic_t;

#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)

/* The Linux asm-generic signal numbers, which is every target pxx has: x86-64,
   i386, aarch64, arm32, riscv and xtensa all use this set. (MIPS, SPARC and
   Alpha renumber from SIGUSR1 up -- none of them is a pxx target, and adding
   one means splitting this block per-arch rather than editing it in place.)
   Read off the host with a generated program rather than typed from memory. */
#define SIGHUP     1
#define SIGINT     2
#define SIGQUIT    3
#define SIGILL     4
#define SIGTRAP    5
#define SIGABRT    6
#define SIGIOT     6
#define SIGBUS     7
#define SIGFPE     8
#define SIGKILL    9
#define SIGUSR1    10
#define SIGSEGV    11
#define SIGUSR2    12
#define SIGPIPE    13
#define SIGALRM    14
#define SIGTERM    15
#define SIGSTKFLT  16
#define SIGCHLD    17
#define SIGCONT    18
#define SIGSTOP    19
#define SIGTSTP    20
#define SIGTTIN    21
#define SIGTTOU    22
#define SIGURG     23
#define SIGXCPU    24
#define SIGXFSZ    25
#define SIGVTALRM  26
#define SIGPROF    27
#define SIGWINCH   28
#define SIGIO      29
#define SIGPOLL    29
#define SIGPWR     30
#define SIGSYS     31
#define SIGUNUSED  31

/* NSIG is a COUNT, not a maximum: signals run 1..64 (32..64 are the realtime
   ones), so `for (i = 1; i < NSIG; i++)' covers them all and `char t[NSIG]'
   indexes safely by signal number. Getting it wrong is silent -- a shell sizes
   its trap table with it. */
#define _NSIG 65
#define NSIG _NSIG

/* The realtime range. crtl reserves none of them (its threads use no
   signals), so a crtl program gets the kernel's whole range, 32..64. On the
   host-libc path glibc keeps 32 and 33 for NPTL and its sigaction refuses
   them, so the values come from glibc at run time, as its own header does.
   seatd's tests (poller.c). feature-crtl-sigrtmin-and-sigrtmax */
#ifdef __PXX_SYSTEM_SIGNAL__
extern int __libc_current_sigrtmin(void);
extern int __libc_current_sigrtmax(void);
#define SIGRTMIN (__libc_current_sigrtmin())
#define SIGRTMAX (__libc_current_sigrtmax())
#else
#define SIGRTMIN 32
#define SIGRTMAX 64
#endif

#define SIG_BLOCK   0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2

#define SA_NOCLDSTOP 0x00000001
#define SA_NOCLDWAIT 0x00000002
#define SA_SIGINFO 0x00000004
#define SA_NODEFER   0x40000000
#define SA_RESETHAND 0x80000000
#define SA_NOMASK    SA_NODEFER
#define SA_ONESHOT   SA_RESETHAND
#define SA_ONSTACK 0x08000000
#define SA_RESTART 0x10000000

/* si_code values for SIGFPE */
#define FPE_INTDIV 1
#define FPE_INTOVF 2
#define FPE_FLTDIV 3

typedef void (*__sighandler_t)(int);
__sighandler_t signal(int sig, __sighandler_t func);
/* The unprefixed spelling, which is what programs actually write. glibc
   publishes both; busybox's include/platform.h defines it for itself ONLY
   under !HAVE_SIGHANDLER_T, and HAVE_SIGHANDLER_T is its DEFAULT -- so a libc
   that publishes only the __-prefixed name gets neither, and shell/hush.c
   fails on a type it was told existed. */
typedef __sighandler_t sighandler_t;
/* 4.4 BSD's name for it, which glibc publishes under __USE_MISC (on by
   default): mksh's sh.h declares its signal table with it. */
typedef __sighandler_t sig_t;
int raise(int sig);
int kill(int pid, int sig);
int killpg(int pgrp, int sig);
/* POSIX puts pthread_kill here; a pxx pthread_t is a long (the kernel tid). */
int pthread_kill(long thread, int sig);

/* POSIX signal surface — TYPES are Linux/glibc-shaped; sigaction/sigprocmask/
   sigaltstack are LINK-ONLY STUBS for now (no rt_sigaction PAL bridge yet), so
   handlers registered through them never fire. Enough for tcc's optional
   crash-backtrace setup to compile and run inert. */
/* Spelled as glibc spells it (__sigset_t, then sigset_t) and under glibc's
   own guards, so a host header crtl does not ship (<spawn.h> pulls
   bits/types/sigset_t.h) sees the type defined and skips its copy rather
   than conflicting. test/c_host_header_needs_cdefs_glue.c */
#ifndef ____sigset_t_defined
#define ____sigset_t_defined
typedef struct __pxx_sigset { unsigned long __val[16]; } __sigset_t;
#endif
#ifndef __sigset_t_defined
#define __sigset_t_defined 1
typedef __sigset_t sigset_t;
#endif

/* The kernel's siginfo: three ints, then a union whose alignment is a long's,
   so it starts at byte 16 on LP64 and byte 12 on ILP32 -- the earlier
   `int __pad0' put si_addr at 16 on both, which is wrong on i386 and arm32.
   128 bytes in all. The member names are the POSIX ones, as macros into the
   union like every libc does it. */
union sigval { int sival_int; void *sival_ptr; };
typedef struct {
  int si_signo;
  int si_errno;
  int si_code;
  union {
    int __pad[sizeof(long) == 8 ? 28 : 29];   /* the union starts at 16 / 12 */
    struct { int __pid; unsigned int __uid; } __kill;
    struct { int __tid; int __overrun; union sigval __val; } __timer;
    struct { int __pid; unsigned int __uid; union sigval __val; } __rt;
    struct { int __pid; unsigned int __uid; int __status; long __utime; long __stime; } __chld;
    struct { void *__addr; } __fault;
    struct { long __band; int __fd; } __poll;
    struct { void *__call_addr; int __syscall; unsigned int __arch; } __sigsys;   /* SIGSYS (seccomp) */
  } __si;
} siginfo_t;
#define si_pid     __si.__kill.__pid
#define si_uid     __si.__kill.__uid
#define si_status  __si.__chld.__status
#define si_utime   __si.__chld.__utime
#define si_stime   __si.__chld.__stime
#define si_value   __si.__rt.__val
#define si_int     __si.__rt.__val.sival_int
#define si_ptr     __si.__rt.__val.sival_ptr
#define si_timerid __si.__timer.__tid
#define si_overrun __si.__timer.__overrun
#define si_addr    __si.__fault.__addr
#define si_band    __si.__poll.__band
#define si_fd      __si.__poll.__fd
#define si_call_addr __si.__sigsys.__call_addr
#define si_syscall   __si.__sigsys.__syscall
#define si_arch      __si.__sigsys.__arch

/* si_code values: the generic senders, and SIGCHLD's reasons */
#define SI_USER     0
#define SI_KERNEL   0x80
#define SI_QUEUE    (-1)
#define SI_TIMER    (-2)
#define SI_MESGQ    (-3)
#define SI_ASYNCIO  (-4)
#define SI_SIGIO    (-5)
#define SI_TKILL    (-6)
/* SIGILL, SIGFPE, SIGSEGV and SIGBUS reasons (Linux uapi asm-generic/siginfo.h) */
#define ILL_ILLOPC 1
#define ILL_ILLOPN 2
#define ILL_ILLADR 3
#define ILL_ILLTRP 4
#define ILL_PRVOPC 5
#define ILL_PRVREG 6
#define ILL_COPROC 7
#define ILL_BADSTK 8
/* FPE_INTDIV..FPE_FLTDIV are above, with signal() */
#define FPE_FLTOVF 4
#define FPE_FLTUND 5
#define FPE_FLTRES 6
#define FPE_FLTINV 7
#define FPE_FLTSUB 8
#define SEGV_MAPERR 1
#define SEGV_ACCERR 2
#define BUS_ADRALN 1
#define BUS_ADRERR 2
#define BUS_OBJERR 3
#define BUS_MCEERR_AR 4
#define BUS_MCEERR_AO 5
#define CLD_EXITED    1
#define CLD_KILLED    2
#define CLD_DUMPED    3
#define CLD_TRAPPED   4
#define CLD_STOPPED   5
#define CLD_CONTINUED 6

/* sigqueue(3): a signal carrying a value, rt_sigqueueinfo underneath. */
int sigqueue(int pid, int sig, const union sigval value);

/* struct sigevent, glibc's 64-byte layout: how timer_create/mq_notify (and
   systemd's code that fills one) ask to be told. feature-crtl-waitid-sigqueue-sigevent */
#define SIGEV_SIGNAL    0
#define SIGEV_NONE      1
#define SIGEV_THREAD    2
#define SIGEV_THREAD_ID 4
typedef struct sigevent {
  union sigval sigev_value;
  int sigev_signo;
  int sigev_notify;
  union {
    int _pad[(64 - 2 * sizeof(int) - sizeof(union sigval)) / sizeof(int)];
    int _tid;
    struct {
      void (*_function)(union sigval);
      void *_attribute;   /* pthread_attr_t *; void * so this header needs no <pthread.h> */
    } _sigev_thread;
  } _sigev_un;
} sigevent_t;
#define sigev_notify_function   _sigev_un._sigev_thread._function
#define sigev_notify_attributes _sigev_un._sigev_thread._attribute
#define sigev_notify_thread_id  _sigev_un._tid

typedef struct {
  void *ss_sp;
  int ss_flags;
  unsigned long ss_size;
} stack_t;

#define SS_ONSTACK 1
#define SS_DISABLE 2
/* glibc's x86-64 values (the kernel's MINSIGSTKSZ and SIGSTKSZ) */
#define MINSIGSTKSZ 2048
#define SIGSTKSZ    8192

#if defined(__x86_64__)
/* The kernel's x86-64 signal context, as glibc's <signal.h> gives it
   (bits/sigcontext.h): the same words, in the same order, as mcontext_t's
   gregs in <sys/ucontext.h>. libgcc's Linux unwinder reads a signal frame
   through it (config/i386/linux-unwind.h). feature-nodisx-gcc-4-7-4-built-by-pxx */
struct _fpstate;
struct sigcontext {
  unsigned long r8, r9, r10, r11, r12, r13, r14, r15;
  unsigned long rdi, rsi, rbp, rbx, rdx, rax, rcx, rsp, rip, eflags;
  unsigned short cs, gs, fs, __pad0;
  unsigned long err, trapno, oldmask, cr2;
  struct _fpstate *fpstate;
  unsigned long __reserved1[8];
};
#endif

/* sa_handler and sa_sigaction SHARE STORAGE, as in glibc and the kernel's
   own struct: a program may set either name and pass SA_SIGINFO (toybox's
   xsignal_flags sets sa_handler), and the flag alone says which shape the
   function has. */
struct sigaction {
  union {
    void (*__sa_handler)(int);
    void (*__sa_sigaction)(int, siginfo_t *, void *);
  } __sigaction_handler;
  sigset_t sa_mask;
  int sa_flags;
  void (*sa_restorer)(void);
};

#define sa_handler   __sigaction_handler.__sa_handler
#define sa_sigaction __sigaction_handler.__sa_sigaction

int sigemptyset(sigset_t *set);
int sigfillset(sigset_t *set);
int sigaddset(sigset_t *set, int sig);

/* sigisemptyset(3) is a GNU extension, not POSIX -- busybox shell/hush.c uses
   it at :2126, :2666, :11907 and :11922 to decide whether a pending-signal set
   needs draining. Returns 1 for empty, 0 for non-empty, and NEVER -1: there is
   no error return, so `if (sigisemptyset(&s) < 0)' can never fire. */
int sigisemptyset(const sigset_t *set);
int sigdelset(sigset_t *set, int sig);
int sigismember(const sigset_t *set, int sig);
/* sigprocmask IS REAL -- see the note in src/signal.c. (It used to say "works
   where sigaction cannot yet"; sigaction became real on 2026-09-04 and the
   clause went with it.) */
int sigprocmask(int how, const sigset_t *set, sigset_t *oldset);
/* pthread_sigmask: the calling thread's mask (rt_sigprocmask is per thread,
   so it is sigprocmask), but POSIX has it RETURN the error number rather
   than set errno. Xorg's input thread blocks every signal with it. */
int pthread_sigmask(int how, const sigset_t *set, sigset_t *oldset);
/* Collect a pending signal from `set'. `info' is the kernel's siginfo
   (rt_sigtimedwait); without that call only si_signo is set. Returns the
   signal number, or -1 with EAGAIN on timeout; a NULL timeout blocks. */
int sigtimedwait(const sigset_t *set, siginfo_t *info,
                 const struct timespec *timeout);
/* sigwaitinfo: sigtimedwait with no timeout. */
int sigwaitinfo(const sigset_t *set, siginfo_t *info);
/* sigwait(3): the same wait with no timeout, reporting through *sig and
   returning a POSITIVE errno -- a different convention in the same family. */
int sigwait(const sigset_t *set, int *sig);
/* sigaction(2) REALLY INSTALLS since 2026-09-04 -- it returned 0 and did
   nothing before, which is what made it a bug rather than a gap. Two things it
   does NOT honour, and it REFUSES the first rather than pretending:
     SA_SIGINFO -> EINVAL. The hook ABI passes one argument, so a three-argument
       handler would be called with two garbage ones -- in signal context, which
       is the worst place for a plausible wrong value.
     sa_mask    -> accepted and NOT installed. No signals are blocked for the
       duration of the handler. Refusing here would reject most real callers
       (busybox fills sa_mask routinely) over a property few depend on, so it is
       recorded rather than hidden. */
int sigaction(int sig, const struct sigaction *act, struct sigaction *oact);

/* sigsuspend is rt_sigsuspend: the mask swap and the wait are one atomic
   kernel call (src/signal.c). It always returns -1, EINTR after a handler. */
int sigsuspend(const sigset_t *mask);
int sigpending(sigset_t *set);
int sigaltstack(const stack_t *ss, stack_t *oss);

int sigandset(sigset_t *dest, const sigset_t *a, const sigset_t *b);
int sigorset(sigset_t *dest, const sigset_t *a, const sigset_t *b);
int siginterrupt(int sig, int flag);
int sighold(int sig);
int sigrelse(int sig);
int sigignore(int sig);
void psignal(int sig, const char *s);

#endif
