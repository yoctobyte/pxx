---
slug: feature-crtl-systemd-tail-batch-2
track: C
prio: 50
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail
tags: [crtl, systemd]
summary: "epoll_pwait2, putspent, AT_* in <elf.h>, splice/tee/vmsplice, POSIX timers (timer_t, struct itimerspec, timer_create & co), strerrorname_np/strerrordesc_np, malloc_trim/malloc_info, putpwent, NI_IDN, <sys/auxv.h> getauxval, ETH_P_* through <net/ethernet.h>, the audit netlink message types."
---

# crtl: systemd census tail, batch 2

- <fcntl.h>: splice, tee, vmsplice (syscalls).
- <time.h>: timer_t (void *, holding the kernel id), struct itimerspec,
  TIMER_ABSTIME, timer_create/settime/gettime/getoverrun/delete.
  SIGEV_THREAD fails with ENOTSUP (it needs a helper thread).
- <string.h>: strerrorname_np (table generated from crtl's <errno.h>, first
  spelling per number: EAGAIN, EDEADLK, EOPNOTSUPP), strerrordesc_np.
- <malloc.h>: malloc_trim (0), malloc_info (glibc's XML, no arenas).
- <pwd.h>: putpwent. <netdb.h>: NI_IDN (a no-op flag).
- <sys/auxv.h>: AT_* keys, getauxval from /proc/self/auxv (read once).
- <net/ethernet.h> includes crtl's <linux/if_ether.h>, as glibc's does.
- <linux/audit.h>: the 1000-2999 message types, kernel uapi values
  (systemd generates its audit type table from them).

Batch 3 (row c_crsd3_26): epoll_pwait2 in <sys/epoll.h>; putspent in
<shadow.h>; the AT_* keys moved to <elf.h>, where glibc has them, and
<sys/auxv.h> includes it.

Each new syscall wrapper is ENOSYS where the target's table lacks it.
Row c_crsd2_26 (gcc-identical on x86-64; i386 matches gcc -m32).

Not here: clone() (needs per-arch child-side asm), GLOB_ALTDIRFUNC
(glob.h refuses it on purpose until it is implemented), getsgnam_r,
updwtmpx, crypt_preferred_method.
