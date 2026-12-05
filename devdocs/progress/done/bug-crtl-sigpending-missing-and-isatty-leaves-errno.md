---
title: "crtl: sigpending() was missing; isatty() on a non-terminal left errno unset"
status: done
owner: claude-dupwt
prio: 30
area: crtl
created: 2026-12-05
closed: 2026-12-05
found-by: rainyday (user/rtsigtest.c, user/ttytest.c under UNITCC=pxx)
---

1. `sigpending` was neither declared nor defined ("call to undeclared
   function"). It now uses rt_sigpending with PXX_KERNEL_SIGSETSIZE, as
   sigsuspend does (src/signal.c, include/signal.h). Also corrected the stale
   header comment that still said sigsuspend fails with ENOSYS.
2. `isatty` returned 0 with errno untouched for a pipe or /dev/null; glibc and
   musl leave ENOTTY. The PAL answers 0 for a CLOSED descriptor as well, so
   on a 0 answer crtl now probes fcntl(F_GETFD): a closed descriptor gets
   EBADF, an open one ENOTTY (src/unistd.c).

Test test/c_sigpending_and_isatty_errno.c, rows c_sigpend26 and c_sigpend_386,
equal to gcc. aarch64 also checked by hand. The first draft of the test read
errno and sigismember inside the same printf as the call, which C leaves
unsequenced (gcc evaluates right to left); the test sequences them.
