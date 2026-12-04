---
slug: feature-crtl-glob-altdirfunc
track: C
prio: 45
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (basic/glob-util.c)
tags: [crtl, glob, systemd]
summary: "GLOB_ALTDIRFUNC was left undefined on purpose (a flag that is defined but ignored reads the real filesystem behind the caller's back). It is implemented now: glob_t has glibc's gl_closedir/gl_readdir/gl_opendir/gl_lstat/gl_stat hooks, in glibc's order, and the walker goes through them when the flag is passed."
---

# crtl: GLOB_ALTDIRFUNC

- <glob.h>: GLOB_ALTDIRFUNC = 1 << 9 (glibc's value); glob_t gains the five
  hook pointers with glibc's GNU types, which also gives it glibc's layout.
  The header note now lists only GLOB_BRACE and GLOB_TILDE as deliberately
  absent.
- src/glob.c: g_stat/g_lstat/g_opendir/g_readdir/g_closedir pick the hook
  or the real call; walk() and record() carry the glob_t (NULL without
  the flag), so no hook is ever called without it.

Row c_globalt26 (glibc-identical): a readdir hook that drops "." and ".."
(systemd's), `.*` and `*` with GLOB_MARK through the hooks, and a plain
glob that calls none of them. c_glob26 (37 rows), the i386 run and the
leak census are unchanged.
