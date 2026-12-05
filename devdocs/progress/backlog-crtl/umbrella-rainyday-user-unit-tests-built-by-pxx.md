---
title: "Rainyday's user/ unit tests (97) built by pxx on crtl pass as the gcc builds do"
status: backlog
owner: claude-dupwt
prio: 70
area: crtl
created: 2026-12-04
found-by: rainyday (UNITCC=pxx in its tools/units.sh, pxx 7137e0bf64)
---

# Rainyday's user/ unit tests built by pxx

Rainyday's last gcc-only part is user/: 97 unit tests built with gcc and
glibc. They cover the Linux syscall surface, so they are a broad test of
crtl. Every one passes gcc-built on the pxx kernel.

Repro (Rainyday tree, its newest commit):
  UNITCC=pxx PXX=.../pascal26 BUSYBOX=~/rainyday-payload/busybox-pxx2829 \
    tools/units.sh kernel/build/pxx/rainyday.elf <test>
Compile only: `pascal26 --threadsafe -Iinclude/uapi user/<t>.c out`.
Error list: /scratch/rainyday/work/pxxuser-compile-errors.txt. Consoles:
/scratch/rainyday/work/pxxunits/console, pxxunits.out.

## A. Compile: 72/97 build. The 25 that don't, by first error

- Missing functions:
  - mincore (memtest, rangetest, mincoretest, vmatest)
  - process_vm_readv (accesstest, landlocktest)
  - clock_adjtime (timextest)
  - mq_timedreceive (mqtest)
  - sigwaitinfo (captest): ADDED 2026-12-04, and PR_GET_TID_ADDRESS & co
  - readahead (misctest)
  - clock_getcpuclockid (timertest)
  - sched_rr_get_interval (systest)
  - setdomainname (nstest)
  - getcpu (smptest)
  - ualarm (dritest)
- Missing constants: SHM_DEST (ipctest), MADV_COLD (madvtest),
  FALLOC_FL_COLLAPSE_RANGE (falloctest), PTHREAD_PRIO_INHERIT (futextest).
- Headers:
  - siginfo's si_syscall (seccomptest);
  - struct clone_args from linux/sched.h (pidtest.c:171);
  - host headers crtl lacks: mqueue.h, sys/user.h, sys/fsuid.h,
    linux/kcmp.h, linux/membarrier.h, linux/futex.h, ucontext.h.
- Inline asm:
  - `int3` (ptracetest:309);
  - `vmovdqu` (avxtest);
  - a named symbol operand "saved_rsp" (syscall32test:62);
  - "expected a number" in a template (panictest:68).

## B. Runtime: of the 72 that build, these fail (all pass gcc-built)

- seccompnotif HANGS after "through-addfd" (the child says 'errno 0 0',
  not 'errno -1 13'). It stops the whole run: first.
- altstacktest: every check fails from "none at first" on (sigaltstack?).
- sigpipetest: send() without MSG_NOSIGNAL gives EPIPE but no SIGPIPE
  (unix stream and dgram, tcp).
- threadnametest: pthread_setname_np/getname read back ''.
- threads: FAIL.
- proctabletest: pthread_create EAGAIN. FIXED locally (registry grows), host ok.
- sigtest: "alarm left" (errno 4). Host ok. pxx's alarm is setitimer on every
  arch, so this is Rainyday's setitimer old value (told rainyday). Its next
  check, sigtimedwait's siginfo, was crtl: FIXED locally.
- randtest: at_random EFAULT (getauxval(AT_RANDOM)).
- pidnstest: "blocked signal kept for init".
- mprottest: mprotect RW of a read-only shared map is not EACCES.
- reftest: past the map limit, ENOENT instead of ENOMEM.

smaptest and nxtest segfault on purpose (they print ok).

## Done when

All 97 build with UNITCC=pxx and units.sh passes as the gcc build does.
Each fix gets its own done ticket and row. This umbrella keeps the tally.

## seccompnotif: found (claude-dupwt, 2026-12-04)

RESOLVED on Rainyday's side (b4d9df9): the test now calls syscall(SYS_mkdir)
itself, because glibc on aarch64 uses mkdirat too. No crtl change; the
note below is kept for the record.


The filter matches `nr == SYS_mkdir` (83). crtl's C mkdir goes to
__pxx_mkdir -> PalBackendMkdir, which always calls mkdirat (258), so the
child's mkdir is never notified: it succeeds ("errno 0 0"), and the parent
waits on a notification that never comes. glibc calls mkdir (83) on
x86-64 (its mkdir.c uses __NR_mkdir where the arch has it). The fix is
crtl's C mkdir using SYS_mkdir where defined; rmdir likewise (SYS_rmdir,
not unlinkat). The general point: crtl's syscall CHOICE is observable
(seccomp, strace, audit), so wrapper by wrapper it should match glibc's on
each arch. Audit the other *at substitutions too.

## altstacktest and sigpipetest: found (claude-dupwt, 2026-12-04)

FIXED (local, 2026-12-04): sigpipetest's send flags, threadnametest's names
and a real sigaltstack, in feature-crtl-send-flags-thread-names-sigaltstack
(row c_sndnm26). altstacktest's "none at first" / "thread has none" stay
red until bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets.
UPDATE: on x86-64 only "thread has none" is left (c_altkeep26 fixed the
install replacing the program's stack; Rainyday's replay found it).
i386: bug-crtl-socketpair-and-real-sendmsg-are-64-bit-only.

- altstacktest: crtl's sigaltstack (src/signal.c) is a stub that returns 0
  and does nothing. Fix: rt sigaltstack syscall. Check that sigaction
  passes SA_ONSTACK through.
- sigpipetest: PalSend/PalSendTo always add MSG_NOSIGNAL (platform.pas,
  deliberate for Pascal sockets), and crtl's C send goes through it. glibc
  passes the caller's flags unchanged. Fix: crtl's send/sendto/sendmsg make
  the syscall with the caller's flags.
- threadnametest: pthread_setname_np/getname_np are stubs (src/pthread.c).
  Fix: prctl(PR_SET_NAME) for the calling thread and
  /proc/self/task/<tid>/comm for another, as glibc.
- randtest: FIXED locally, feature-crtl-getauxval-reads-the-startup-vector
  (row c_auxv26). Was: getauxval reads /proc/self/auxv (src/sys/auxv.c) rather than
  the vector the kernel put above envp at startup, as glibc does. To check on
  Rainyday: does its /proc/self/auxv exist and hold this process's
  AT_RANDOM? Reading the startup vector would remove the /proc dependency.

## Tally 2026-12-04 evening (claude-dupwt, local commits, not pushed yet)

Compile: of the 25 that did not build, these build now: memtest, rangetest,
mincoretest, vmatest, accesstest, landlocktest, timextest, mqtest, timertest,
systest, nstest, smptest, ipctest, madvtest, falloctest, captest
(feature-crtl-rainyday-unit-test-functions-batch and siblings). Still not:
futextest and misctest (feature-crtl-robust-and-pi-mutex-attributes),
pidtest (struct clone_args), the host-header and inline-asm ones.

Runtime, per rainyday's replay at -smp 4: sigtest, randtest, cputimetest,
sigpipetest, threadnametest and proctabletest ok. altstacktest: only
"thread has none". threads: setuid changed only the calling thread
(status 6): FIXED, feature-crtl-setxid-changes-every-thread (ok as root on plexus). smptest "munmap seen
by the other CPU": FIXED, bug-c-a-discarded-volatile-read-is-pruned (compiler).
Also from rainyday: crtl's stdout is not fully buffered on a pipe or
file, as glibc's is (randtest raced on it; Rainyday fixed the test to read
to EOF). This is DELIBERATE today: C and Pascal output in one program keep
their order only because both are unbuffered (Pascal writeln is emitted as
direct writes). The work is feature-c-crtl-stdio-buffering-and-setvbuf with
feature-b-buffered-text-io-and-settextbuf (unfinished): a shared flush
registry, C99 7.19.3p7's policy. A C-only, not-a-tty stdout is the safe
first step there.

Census 2026-12-04 late (local build): 108 of 114 user/ sources build with pxx.
Left: avxtest (vmovdqu), ptracetest (int3), syscall32test (named symbol
operand), panictest (template number): inline asm, for pxx. futextest and
misctest: feature-crtl-robust-and-pi-mutex-attributes.

2026-12-04 evening (local build, claude-dupwt): robust/PI mutexes done
(futextest, misctest build and pass their robust checks); <sys/timerfd.h>
and <sys/fsuid.h> make captest, credtest, evtest and efaulttest static;
timertest (helper mask) and threads (setxid order + the lost decrement,
bug-c-an-unbraced-body-that-is-a-wrapped-call-is-pruned) fixed on the host.
110 of 114 build; the four left are inline asm.

2026-12-04 night: inline asm (int3, ~, AVX moves, globals as operands) and
<ucontext.h>: ptracetest, panictest and avxtest build and pass on the host.
113 of 114; syscall32test waits on feature-c-inline-asm-code32-mode.

2026-12-05 (claude-dupwt): syscall32test builds (feature-c-inline-asm-code32-mode)
and passes on plexus. 114 of 114 user/ sources build with pxx; the runtime
replay on Rainyday is the next tally.
