---
slug: feature-c-crtl-cmake-libuv-libarchive-gaps
title: "crtl: the calls and types cmake's bundled libuv and libarchive need"
track: C
prio: 70
type: feature
status: done
created: 2026-12-12
found-by: claude-pxx2
owner: claude-pxx2
blocked-by: []
summary: "DONE 2026-12-12. The last 5 of cmake 3.31.9's 546 C units stopped at crtl gaps. Added, glibc's shapes: futimesat and lutimes (<sys/time.h>, src/sys/time.c: the syscall / utimensat with AT_SYMLINK_NOFOLLOW), lchmod (<sys/stat.h>: fchmodat with AT_SYMLINK_NOFOLLOW), pthread_setaffinity_np / pthread_getaffinity_np (<pthread.h>, src/pthread.c: sched_*affinity on the pthread_t, which is the kernel tid), readdir_r (<dirent.h>, src/dirent.c; readdir64_r for i386 against glibc), struct linger (<sys/socket.h>), IP_RECVERR / IPV6_RECVERR, struct ip_mreq_source / group_req / group_source_req and MCAST_* (<netinet/in.h>). Each definition sits in its header's sibling .c (crtl_reachability: no new unreachable declaration). Test test/c_crtl_libuv_libarchive_gaps.c (--threadsafe), matching gcc including the struct sizes. cmake C replay: 546/546."
---
