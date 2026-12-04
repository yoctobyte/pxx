---
title: "crtl: setuid and kin change every thread (the setxid broadcast), as glibc"
status: done
owner: claude-dupwt
prio: 60
area: crtl
created: 2026-12-04
found-by: rainyday threads test (UNITCC=pxx, root): "setuid with threads: status 6"
---

Linux keeps credentials per thread. POSIX's setuid changes the process,
and glibc bridges the gap by having every other thread repeat the call
(SIGSETXID). crtl's setuid/setgid/setresuid/setresgid/setreuid/setregid
(and seteuid/setegid over them) changed only the caller, so the other
thread kept uid 0.

Now crtl_setxid (src/unistd.c) makes the call, and on success calls
__crtl_setxid_hook. pthread.c sets that hook from its constructor, so a
program without threads is unchanged. Under the registry lock the hook
sends signal 63 to every registered thread, and to the main thread when a
worker calls. Each handler repeats the syscall and counts down. The
caller waits for the count, bounded at 2 s so it can never hang. Like
glibc's SIGSETXID, signal 63 cannot be blocked once threads are linked in:
sigprocmask/pthread_sigmask drop it from a blocking set. Limits: a thread
pxx made outside crtl's registry (a Pascal TThread) is not reached, and
setgroups is not yet broadcast.

Measured as root on plexus: Rainyday's threads test is "ok" pxx-built
(was status 6), the same as gcc.

Test: row c_setxid26 (test/c_crtl_setuid_changes_every_thread.c) vs gcc.
As root, the old compiler prints status 6; as a user the row checks the
broadcast returns promptly past a thread that blocked every signal. The
pthread, signal, c_swinfo26 and c_rdbatch26 rows still pass.
