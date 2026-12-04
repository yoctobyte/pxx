---
title: "crtl: send/sendto keep the caller's flags (SIGPIPE), thread names are kept, sigaltstack is real"
status: done
owner: claude-dupwt
prio: 60
area: crtl
created: 2026-12-04
found-by: rainyday (UNITCC=pxx tools/units.sh: sigpipetest, threadnametest, altstacktest)
---

Three crtl gaps found by Rainyday's user/ unit tests built with pxx
(umbrella-rainyday-user-unit-tests-built-by-pxx). All three pass gcc-built.

- send/sendto (src/netinet/in.c): went through PalSend, which adds
  MSG_NOSIGNAL to every send (deliberate for Pascal sockets). So a C send
  to a closed peer gave EPIPE but never raised SIGPIPE. On 64-bit Linux-ABI
  targets they are now sendto(2) with the caller's flags, as glibc does,
  and as sendmsg/recvmsg already were. The PAL fallback stays elsewhere.
- pthread_setname_np/getname_np (src/pthread.c): stubs that kept nothing.
  Now prctl(PR_SET_NAME/PR_GET_NAME) for the calling thread, and
  /proc/self/task/<tid>/comm for another (a pthread_t here is the tid).
  ERANGE for a name over 15 bytes or a buffer under 16, as glibc.
- sigaltstack (src/signal.c): a stub answering 0. Now sigaltstack(2).
  The initial state still differs from glibc: pxx's signal runtime
  registers its own alternate stack, see
  bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets.

Test: row c_sndnm26 (test/c_crtl_send_sigpipe_thread_names_sigaltstack.c),
x86-64 and aarch64 (qemu) against gcc. It fails on the compiler before
the change (control on a scratch copy of 7137e0bf64-era pascal26). i386 is
not in the row: socketpair is ENOSYS there,
bug-crtl-socketpair-and-real-sendmsg-are-64-bit-only.
Existing socket/signal rows still pass (crtl_smg26, c_sockfam26,
c_rumpapi26, c_scm, c_saflg26, c_ressend26).

seccompnotif, the fourth finding (mkdir via mkdirat), was resolved on
Rainyday's side (b4d9df9): the test calls syscall(SYS_mkdir) itself.
