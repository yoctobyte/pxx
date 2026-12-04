---
title: "crtl: the functions, headers and fixes Rainyday's unit tests needed (mqueue.h, SIGEV_THREAD timers, preadv past 4 GiB, ...)"
status: done
owner: claude-dupwt
prio: 60
area: crtl
created: 2026-12-04
found-by: rainyday unit tests (UNITCC=pxx); umbrella-rainyday-user-unit-tests-built-by-pxx
---

Added, each the kernel's call (ENOSYS where the target has no number):
- mincore (sys/mman.h), process_vm_readv/writev (sys/uio.h),
  clock_adjtime (sys/timex.h), adjtime (sys/time.h, over adjtimex's
  single-shot offset, as glibc), sched_rr_get_interval, getcpu,
  sched_getcpu (sched.h), setdomainname, ualarm (unistd.h),
  clock_getcpuclockid (time.h), pthread_getcpuclockid (pthread.h),
  readahead (fcntl.h, the 64-bit offset split per arch),
  preadv2/pwritev2 + RWF_* (sys/uio.h), sendmmsg/recvmmsg + struct
  mmsghdr (sys/socket.h; one sendmsg/recvmsg per entry where crtl's
  msghdr is not the kernel's).
- <mqueue.h>, new: mq_open (the leading '/' required and stripped, as
  glibc), close, unlink, send/timedsend, receive/timedreceive, notify,
  getattr/setattr.
- Constants: MADV_FREE..MADV_POPULATE_WRITE, SHM_DEST, SHM_LOCKED,
  SHM_HUGETLB, SHM_NORESERVE, the rest of FALLOC_FL_*, MSG_WAITFORONE,
  MSG_BATCH, MSG_ZEROCOPY.
- timer_create with SIGEV_THREAD: was ENOTSUP. A helper thread per timer
  waits on signal 64 (SIGEV_THREAD_ID aims the kernel timer at it) and
  calls the function. Ids are tagged slots that time.c maps back to the
  kernel's. The thread half is in pthread.c and is hooked in by a
  constructor, so a program without <pthread.h> still gets ENOTSUP and
  pulls in no threads. Limit: a process-directed signal 64 may wake a
  helper.

Fixed:
- preadv/pwritev masked the offset to 32 bits on every target. A 64-bit
  kernel reads the whole offset from the low register, so on x86-64 an
  offset at or past 4 GiB was read from offset mod 4 GiB. The low word is
  now the offset cast to unsigned long.
- munmap/mprotect returned -1 without setting errno.

Host, pxx vs gcc builds of Rainyday's tests: memtest, rangetest,
mincoretest, vmatest, accesstest, systest, nstest, smptest (but see
below), ipctest, madvtest, falloctest, timextest, mqtest and timertest
behave as gcc's (timextest and mqtest fail identically for the non-root
host).

Not here: misctest needs robust mutexes
(feature-crtl-robust-and-pi-mutex-attributes). smptest's "munmap seen by
the other CPU" is a compiler bug, bug-c-a-discarded-volatile-read-is-pruned.

Test: row c_rdbatch26 (test/c_crtl_rainyday_unit_batch.c) vs gcc, x86-64.
i386 differs only where socketpair is ENOSYS
(bug-crtl-socketpair-and-real-sendmsg-are-64-bit-only). aarch64 under
qemu-user: process_vm_readv/preadv2 ENOSYS and SIGEV_THREAD_ID EINVAL are
qemu's. Still green: c_uio26, c_mtdtkc26, c_crwait26, c_crsd2_26, the
socket and pthread rows.
