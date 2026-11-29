---
slug: feature-crtl-gettid-syncfs-close-range-renameat2
track: crtl
prio: 50
type: feature
status: done
owner: pxx2
created: 2026-11-29
closed: 2026-11-29
found-by: pxx2 (umbrella-pxx-compiles-systemd: gettid 12 units, AT_NO_AUTOMOUNT 6, syncfs 4, WNOWAIT, close_range, renameat2 2 each)
tags: [crtl, unistd, stdio, fcntl, wait]
summary: "The GNU calls and flags libsystemd uses, as glibc declares them under _GNU_SOURCE: gettid/syncfs/close_range (+ CLOSE_RANGE_UNSHARE/CLOEXEC) in <unistd.h>, renameat2 (+ RENAME_NOREPLACE/EXCHANGE/WHITEOUT) in <stdio.h>, AT_NO_AUTOMOUNT/AT_RECURSIVE in <fcntl.h>, and WSTOPPED/WEXITED/WNOWAIT in <sys/wait.h>. Plain syscalls in src/unistd.c, ENOSYS where a target's table has no number. Test: c_gnulim26 against gcc, static and through pxx --link."
---

# gettid, syncfs, close_range, renameat2

All four are thin syscalls; crtl already had the numbers in <sys/syscall.h>.

- gettid falls back to getpid on a target without SYS_gettid; a
  single-threaded process's answer is the same.
- renameat2 with flags 0 falls back to renameat where there is no
  SYS_renameat2.
- renameat2 is declared in <stdio.h> (glibc's place) but defined in
  src/unistd.c, beside renameat, which already worked that way. A program
  that includes only <stdio.h> links it and imports nothing from glibc.
- src/unistd.c now starts with `#define _GNU_SOURCE 1`.

The test checks every constant, gettid against getpid in the main thread,
syncfs on a directory and EBADF, close_range over two descriptors and EINVAL
for first > last, and renameat2 for ENOENT, RENAME_NOREPLACE onto an
existing and onto a new name, and RENAME_EXCHANGE, comparing the file
contents after each.

waitid itself (and siginfo_t's `_sifields`, the 4 units that stop there) is
the next slice.
