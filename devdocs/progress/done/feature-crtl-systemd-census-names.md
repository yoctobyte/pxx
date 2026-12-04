---
slug: feature-crtl-systemd-census-names
track: C
prio: 50
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (umbrella-pxx-compiles-systemd)
tags: [crtl, systemd]
summary: "Constants the systemd census reached that crtl lacked, all with Linux/glibc values: every address family (systemd builds its af-list from the full set), SOCK_DCCP, IFTODT/DTTOIF, AT_EACCESS, F_OFD_GETLK/SETLK/SETLKW, PRIO_MIN/MAX, CLONE_PIDFD, the ILL_/FPE_/SEGV_/BUS_ si_codes, TIOCGPKT, TIOCINQ, TIOCGPTPEER, PR_GET/SET_KEEPCAPS and PR_SET_MM with its sub-options, UTMPX_FILE/WTMPX_FILE, and the access() modes from <fcntl.h> as glibc has them."
---

# crtl: the names the systemd census tail asked for

All values are the Linux uapi ones and match glibc on x86-64. They are the
same on every Linux target pxx builds for, except the tty ioctls, which
follow sys/ioctl.h's existing per-target split. TIOCGPKT and TIOCGPTPEER are
not defined for Xtensa.

| header | added |
| --- | --- |
| sys/socket.h | AF_/PF_ AX25 IPX APPLETALK NETROM BRIDGE ATMPVC X25 ROSE DECnet NETBEUI SECURITY KEY ASH ECONET ATMSVC RDS SNA IRDA PPPOX WANPIPE LLC IB MPLS CAN TIPC BLUETOOTH IUCV RXRPC ISDN PHONET IEEE802154 CAIF ALG NFC VSOCK KCM QIPCRTR SMC XDP MCTP, AF_FILE, AF_ROUTE; SOCK_DCCP |
| dirent.h | IFTODT, DTTOIF |
| fcntl.h | AT_EACCESS, F_OFD_GETLK/SETLK/SETLKW, R_OK/W_OK/X_OK/F_OK (glibc's fcntl.h has them; systemd's os-util.c includes no unistd.h) |
| sys/resource.h | PRIO_MIN, PRIO_MAX |
| sched.h | CLONE_PIDFD |
| signal.h | ILL_*, FPE_FLTOVF..FLTSUB, SEGV_MAPERR/ACCERR, BUS_* |
| sys/ioctl.h | TIOCGPKT, TIOCINQ, TIOCGPTPEER |
| sys/prctl.h | PR_GET/SET_KEEPCAPS, PR_SET_MM and PR_SET_MM_* |
| utmpx.h | _PATH_UTMPX, _PATH_WTMPX, UTMPX_FILE, WTMPX_FILE |

Row c_crsdn26 prints them and matches gcc.

Census tail (the 93 units failing at pxx2's 2026-11-29 run, replayed with
--threadsafe --shared-runtime as libsystemd is built): 36/93 compile after
this and the FILE/DIR tag and crtl-macro fixes, i.e. 605/662 overall.
Still open, by group: _Generic no match (5), host bits/floatn.h
__GNUC_PREREQ in #if (4), siginfo _sifields (4), __uint64_t (3), exp10 (3),
AT_RANDOM/AT_PHDR/AT_SECURE needing getauxval (6), struct sigevent (2),
NI_IDN (2), GLOB_ALTDIRFUNC (2), and functions: waitid, dup3,
strerrorname_np, get_current_dir_name, putpwent, malloc_info,
copy_file_range, getsgnam_r, updwtmpx, crypt_preferred_method.
