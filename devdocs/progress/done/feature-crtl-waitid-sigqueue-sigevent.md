---
slug: feature-crtl-waitid-sigqueue-sigevent
track: C
prio: 50
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (umbrella-pxx-compiles-systemd)
tags: [crtl, systemd, signals]
summary: "waitid(2) with idtype_t (P_ALL/P_PID/P_PGID/P_PIDFD) in <sys/wait.h>, which now brings siginfo_t as glibc's does; sigqueue(3) over rt_sigqueueinfo; struct sigevent / sigevent_t in glibc's 64-byte layout with SIGEV_*; SPLICE_F_* in <fcntl.h>."
---

# crtl: waitid, sigqueue, struct sigevent, SPLICE_F_*

- **waitid**: syscall(SYS_waitid, idtype, id, infop, options, NULL).
  <sys/wait.h> includes <signal.h> for siginfo_t, as glibc's does.
- **sigqueue**: fills the siginfo glibc fills (SI_QUEUE, this pid and uid,
  the value) and calls rt_sigqueueinfo.
- **struct sigevent**: value, signo, notify, then a union padded to 64 bytes
  holding _tid and _sigev_thread (function, attributes). The attribute
  pointer is void * so <signal.h> needs no <pthread.h>.
  sigev_notify_function, sigev_notify_attributes, sigev_notify_thread_id.
- **SPLICE_F_MOVE/NONBLOCK/MORE/GIFT** next to the other GNU fcntl.h names.

Row c_crwait26: waitid on a forked child, sigqueue to an SA_SIGINFO
handler, the sigevent offsets, the flags. Matches gcc.
