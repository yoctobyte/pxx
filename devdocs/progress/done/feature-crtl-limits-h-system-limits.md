---
slug: feature-crtl-limits-h-system-limits
track: crtl
prio: 50
type: feature
status: done
owner: pxx2
created: 2026-11-29
closed: 2026-11-29
found-by: pxx2 (umbrella-pxx-compiles-systemd: 17 libsystemd/libudev units stopped at LINE_MAX or HOST_NAME_MAX)
tags: [crtl, limits]
summary: "crtl's <limits.h> had the POSIX minimums (_POSIX_*, _POSIX2_*) but none of the system's actual limits that glibc gives on Linux: LINE_MAX, HOST_NAME_MAX, LOGIN_NAME_MAX, TTY_NAME_MAX, NGROUPS_MAX, PIPE_BUF, MAX_CANON/MAX_INPUT, XATTR_*_MAX, RTSIG_MAX, MQ_PRIO_MAX, DELAYTIMER_MAX, AIO_PRIO_DELTA_MAX and the bc/regex utility limits. Added with the values measured from x86-64 glibc (gcc -dM). Test: c_gnulim26 prints them all against gcc."
---

# <limits.h>: the system limits

systemd sizes buffers with LINE_MAX and HOST_NAME_MAX (17 units of the 662).
POSIX lets <limits.h> omit a limit only when it is indeterminate, and on
Linux these are fixed. They were compared against `gcc -E -dM` with glibc's
<limits.h>; a script listed every name glibc defines that crtl lacked.

Left as they were, on purpose:

- PTHREAD_KEYS_MAX stays 128 in <pthread.h>, where glibc says 1024. crtl's
  key table (src/pthread.c) really is that long, and the constant is what
  sizes it.
- PTHREAD_STACK_MIN stays in <pthread.h>; glibc also puts it in <limits.h>.
- SEM_VALUE_MAX stays in <semaphore.h>. glibc spells it (2147483647) in
  <limits.h>, and a second spelling would be a macro redefinition for a
  program that includes both.
- IOV_MAX: crtl defines it unconditionally; glibc only under _XOPEN_SOURCE.
