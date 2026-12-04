---
title: "crtl: <ftw.h> (ftw/nftw), struct clone_args, siginfo's SIGSYS fields"
status: done
owner: claude-dupwt
prio: 55
area: crtl
created: 2026-12-04
found-by: rainyday fuzz, pidtest and seccomptest (UNITCC=pxx compile errors)
---

- <ftw.h>, new: nftw with FTW_PHYS, FTW_MOUNT, FTW_DEPTH and
  FTW_ACTIONRETVAL (CONTINUE/STOP/SKIP_SUBTREE/SKIP_SIBLINGS), and ftw,
  which follows links and reports a dangling one as FTW_NS, as glibc.
  FTW_CHDIR is refused with EINVAL, not ignored. nopenfd is not a limit:
  there is one stream per level.
- linux/sched.h: struct clone_args (clone3's eleven 64-bit fields),
  CLONE_ARGS_SIZE_VER0..2, CLONE_CLEAR_SIGHAND, CLONE_INTO_CGROUP,
  CLONE_NEWTIME.
- signal.h: siginfo_t's SIGSYS member, si_call_addr/si_syscall/si_arch.

With these, 108 of Rainyday's 114 user/ sources build with pxx. The six
left: four inline-asm encodings (vmovdqu, int3, a named symbol operand, a
template number) and two that need robust/PI mutexes
(feature-crtl-robust-and-pi-mutex-attributes).

Test: row c_ftw26 (test/c_crtl_ftw_clone_args_sigsys.c) vs gcc on x86-64
and gcc -m32 on i386: walk order and flags, ACTIONRETVAL, a stop value,
the base/level fields, a depth-first rm, siginfo offsets (16/24/28 and
12/16/20), and clone_args 88/32/80.
