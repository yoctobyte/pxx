---
slug: feature-crtl-exp10-dup3-copy-file-range-get-current-dir-name-sys-pidfd-h
track: C
prio: 50
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (umbrella-pxx-compiles-systemd)
tags: [crtl, systemd, math]
summary: "GNU calls the systemd census reached: exp10/exp10f (math.c), dup3, copy_file_range and get_current_dir_name (unistd.c), and a new <sys/pidfd.h> (pidfd_open/getfd/send_signal/getpid, PIDFD_* and struct pidfd_info). Without crtl's sys/pidfd.h, systemd's override include_next'ed the HOST's, whose bits/types/siginfo_t.h redefined si_pid as `_sifields._kill.si_pid` over crtl's siginfo_t: the four `no member named _sifields` units."
---

# crtl: exp10, dup3, copy_file_range, get_current_dir_name, <sys/pidfd.h>

- **exp10(x)**: integral exponents within ±22 are exact (10^22 is the
  largest exactly representable power of ten); everything else is exp(x·ln10)
  with ln10 as a double-double, the same shape as exp2. exp10(23) is
  correctly rounded (9.9999999999999992e+22, the literal 1e23), and glibc is
  one ulp above that; the row leaves 23 out.
- **dup3, copy_file_range**: plain syscalls, ENOSYS without a number.
- **get_current_dir_name**: $PWD when it names the same dev/inode as ".",
  else getcwd(NULL, 0), as glibc does.
- **<sys/pidfd.h>** (new header and src/sys/pidfd.c, added to
  pxx/runtime_all.h): glibc 2.36's surface. pidfd_getpid parses the Pid: line
  of /proc/self/fdinfo/<fd> and returns ESRCH for -1 and EREMOTE for 0.

compiler/crtl_names.inc regenerated (898 functions).
Row c_crgnu26 matches gcc.
