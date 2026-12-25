---
summary: "crtl's abort() is `__pxx_exit(134)` (lib/crtl/src/stdlib.c:176): a parent's waitpid sees WIFEXITED 134, not WIFSIGNALED with SIGABRT; no core dump; a SIGABRT handler never runs. Also missing: NT_SIGINFO and NT_FILE in elf.h, IPV6_MTU_DISCOVER and IPV6_MTU in netinet/in.h."
type: bug
track: C
prio: 40
status: done
created: 2026-12-25
found-by: rainyday-2 (reported to claude-cxx; Rainyday's tests work around it since 9fc75f5f)
tags: [cfront, crtl, signals, headers]
---

# crtl abort() exits 134 instead of raising SIGABRT

    void abort(void)     { __pxx_exit(134); }   /* 128 + SIGABRT(6) */

C (7.22.4.1) and POSIX require abort() to raise SIGABRT and never return:
the process ends by the signal (WIFSIGNALED, WTERMSIG == SIGABRT, a core
dump where enabled), and a SIGABRT handler that is installed runs first.

The usual implementation, as glibc and musl do it:

1. unblock SIGABRT (sigprocmask SIG_UNBLOCK);
2. raise(SIGABRT);
3. if a handler returned: set SIGABRT to SIG_DFL, unblock, raise again;
4. last resort: _exit(127).

atexit handlers and stdio flushing stay skipped, as now.

## Headers, noticed on the way

- elf.h: `NT_SIGINFO` (0x53494749) and `NT_FILE` (0x46494c45), the core
  file note types.
- netinet/in.h: `IPV6_MTU_DISCOVER` (23) and `IPV6_MTU` (24).

Values as glibc's and Linux's uapi headers. Check them against
/usr/include before adding.

Lane: C library (frank / pxx2). Not urgent for Rainyday.

**Status: fixed 2026-12-25 (dupwt).** As described; ESP keeps exit(134), it has no
signals. All of in6.h's IPV6_ options were added. test/c_abort_raises_sigabrt.c.
