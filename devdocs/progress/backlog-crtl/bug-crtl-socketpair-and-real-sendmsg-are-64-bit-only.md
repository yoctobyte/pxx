---
title: "crtl: socketpair answers ENOSYS on i386 and arm32; the real sendmsg/recvmsg/sendto are 64-bit only"
status: backlog
owner: ""
prio: 40
area: crtl
created: 2026-12-04
found-by: test c_crtl_send_sigpipe_thread_names_sigaltstack (claude-dupwt), --target=i386
---

src/netinet/in.c uses the real socketpair, sendmsg and recvmsg (and,
since today, send/sendto with the caller's flags) only where
`__SIZEOF_LONG__ == 8` (b034645b41). On i386, socketpair is the ENOSYS
stub. A program that ignores the result, as most do, then closes its
uninitialised sv[1]. The probe closed fd 1 and printed nothing.

i386, arm32 and riscv32 Linux all have the direct calls (socketpair 360,
sendto 369, sendmsg 370 and recvmsg 372 on i386, since Linux 4.3), and
crtl's syscall.h defines them. The 64-bit guard was conservative. It
cannot simply become `__linux__`, because pxx predefines that on every
target, minix's i386 ABI included. The fix needs a predicate for "Linux
call numbers, native", or a list of the 32-bit Linux arches, plus a check
that crtl's struct msghdr/cmsghdr match the 32-bit kernel layout (glibc
i386: msghdr 28 bytes, cmsghdr 12).
