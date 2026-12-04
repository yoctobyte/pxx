---
title: "crtl: sigtimedwait fills siginfo, sigwaitinfo exists, the thread registry grows past 64, prctl's option numbers"
status: done
owner: claude-dupwt
prio: 60
area: crtl
created: 2026-12-04
found-by: rainyday unit tests (UNITCC=pxx): sigtest, proctabletest, captest
---

Found by Rainyday's user/ unit tests built with pxx
(umbrella-rainyday-user-unit-tests-built-by-pxx):

- sigtimedwait ignored `info` (NULL went to the kernel), so sigtest read
  si_signo out of an untouched struct. It is now rt_sigtimedwait(2) with
  the caller's info and timeout. crtl's timespec is two longs, the
  kernel's layout on every Linux target, and the BSD and Minix ABIs
  translate the number. Without the call, si_signo is still set.
- sigwaitinfo did not exist (captest). Added: sigtimedwait with no timeout.
- pthread_create gave EAGAIN for the 65th live thread: the tid registry
  was one fixed array of 64 (proctabletest runs 300). It now grows in
  chunks of 64, up to 16384. Slot addresses are handed to the PAL and the
  trampoline, so chunks never move or get freed. The first chunk is
  static, so up to 64 threads allocate nothing, as before.
- sys/prctl.h lacked most top-level option numbers (captest:
  PR_GET_TID_ADDRESS). The rest were added with the kernel's values.

Host results: sigtest ok, proctabletest ok, captest identical to gcc
(non-root host). On Rainyday, sigtest's "alarm left" is its kernel's
setitimer old value: pxx's alarm is setitimer on every arch, and the host
kernel answers 4.999 s.

Test: row c_swinfo26 (test/c_crtl_sigtimedwait_info_and_300_threads.c)
vs gcc on x86-64, i386 and aarch64. The old compiler cannot build it.
The pthread rows (c_errno_per_thread26*, c_pjoin26*, c_pdetach26*,
c_pcancel26*, crtl_prm26, c_ptrw26*) still pass.
