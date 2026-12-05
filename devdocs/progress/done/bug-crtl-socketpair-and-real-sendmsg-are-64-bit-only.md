---
title: "crtl: socketpair answers ENOSYS on i386 and arm32; the real sendmsg/recvmsg/sendto are 64-bit only"
status: done
owner: claude-dupwt
closed: 2026-12-05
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

## Fixed 2026-12-05 (claude-dupwt)

The three `__SIZEOF_LONG__ == 8` guards in src/netinet/in.c (raw sockaddr
families, send/sendto with the caller's flags, real sendmsg/recvmsg/
socketpair) now test one predicate, `__CRTL_LINUX_NET_CALLS`: every target
but ESP (lwIP behind the PAL) and wasm (WASI). A non-Linux kernel gets the
Linux numbers through its in-program translator, as the BSDs and NT already
did on x86-64; minix's (the one 32-bit translator) answers ENOSYS for what it
does not map, which is what the stub said. crtl's msghdr/cmsghdr are written
in size_t, so on ILP32 they are already the kernel's 28/12 bytes.

Test test/c_socketpair_sendmsg_unix_32bit.c: socketpair, MSG_DONTWAIT and
MSG_PEEK, a pipe end passed with SCM_RIGHTS, an abstract AF_UNIX datagram
bind/sendto. Rows c_sockpair26, c_sockpair_386, c_sockpair_arm32, all equal
to gcc x86-64. riscv32 passes by hand. On latest-b1519d632c the i386 build
printed `socketpair -1`.
