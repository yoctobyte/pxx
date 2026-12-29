---
summary: "crtl had no <search.h>, <error.h>, <iso646.h>, <stdnoreturn.h>, <stdckdint.h>, <stdbit.h>, <tar.h>, <cpio.h>, <nl_types.h>, <wait.h> and <sys/errno.h> and its like"
type: feature
prio: 45
track: C
---

# crtl had no <search.h>, <error.h>, <iso646.h>, <stdnoreturn.h>, <stdckdint.h>, <stdbit.h>, <tar.h>, <cpio.h>, <nl_types.h>, <wait.h> and <sys/errno.h> and its like

**Status: done 2026-12-29 (dupwt).** Programs for other targets could not include them; on x86-64 the host file was read. <search.h> is an AVL tree, an open hash table, lsearch and insque. Still missing: aio, argp, argz, envz, fmtmsg, fts, monetary, obstack, sys/queue, wordexp.
