---
title: "crtl: <sys/timerfd.h>, <sys/fsuid.h>, the main tid address; timer helper and setuid order for Rainyday"
status: done
owner: claude-dupwt
prio: 70
area: crtl
created: 2026-12-04
found-by: rainyday's replay with UNITCC=pxx (captest, credtest, evtest, efaulttest dynamic; timertest, threads)
---

- <sys/timerfd.h> (timerfd_create/settime/gettime) and <sys/fsuid.h>
  (setfsuid/setfsgid; the 32-bit calls on i386), new. Without them those
  programs took the host's headers and their calls linked the host glibc
  DYNAMICALLY (an ELF interpreter, NEEDED libc.so.6); on Rainyday's initrd,
  with no ld.so, they were "not found". The silent fallback is
  feature-c-a-static-build-refuses-a-host-libc-symbol.
- The main thread's set_tid_address at start, as glibc: captest's
  PR_GET_TID_ADDRESS.
- The SIGEV_THREAD helper thread blocks every signal but the setxid one, as
  glibc's: a process-directed signal may go to any thread that does not
  block it (Rainyday picks any, Linux prefers the main thread), and
  timertest's SIGUSR1 handler ran in the helper, behind main's back.
- setuid and friends signal the other threads FIRST, then change the caller,
  as glibc: once the caller had dropped root, Rainyday refused its tgkill to
  a thread that kept root (EPERM). Linux exempts one thread group; Rainyday
  does not (told). A refused call is refused for every thread alike.
- Seen with that: the failed send's decrement was itself lost
  (bug-c-an-unbraced-body-that-is-a-wrapped-call-is-pruned), so the
  broadcast waited its 2000 polls, 20-40 s at Rainyday's HZ=100.

Host as root: captest, evtest, efaulttest, timertest and threads ok, all
static. credtest's set-user-id exec cannot be judged here (the scratch
mount; gcc's build prints nothing either): Rainyday's VM decides.

Test: row c_tfd26 (test/c_crtl_timerfd_fsuid_tid_address.c) vs gcc,
gcc -m32 and on aarch64, plus a check that the binary has no INTERP.
