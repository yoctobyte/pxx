---
slug: bug-crtl-file-and-dir-forward-declared-by-the-libc-tag-are-incomplete
track: C
prio: 50
type: bug
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (umbrella-pxx-compiles-systemd)
tags: [crtl, stdio, dirent, systemd]
summary: "systemd's basic-forward.h declares `typedef struct _IO_FILE FILE;` and `typedef struct __dirstream DIR;`, the tags glibc and musl both use. crtl named its structs PxxCrtlFile and __pxx_dir, so the forward typedef won and crtl's own stdio.c and dirent.c then saw an incomplete FILE and DIR: `'fmem' taken from an INCOMPLETE type` at stdio.c:160 in 72 of the 93 failing systemd units, and `'fd'` in 4 more. crtl now uses the libc tags."
---

# crtl's FILE and DIR use glibc's and musl's struct tags

## Symptom

```c
#include <stdlib.h>
#include <unistd.h>
typedef struct _IO_FILE FILE;     /* systemd basic-forward.h */
#include <stdio.h>
```

pxx: `stdio.c:160: error: C: 'fmem' taken from an INCOMPLETE type`.
<stdlib.h> and <unistd.h> pull crtl sources in, so stdio.c is parsed after
the forward typedef and inherits its FILE (struct _IO_FILE, never defined).
Without those two includes first it did not reproduce.

## Fix

lib/crtl/include/stdio.h and src/stdio.c: `struct PxxCrtlFile` is now
`struct _IO_FILE`. lib/crtl/include/dirent.h and src/dirent.c:
`struct __pxx_dir` is now `struct __dirstream`. Both names are reserved and
are what glibc and musl use. Code that forward-declares FILE or DIR by tag
relies on that (systemd says so in its comment: the tags appear in C++
mangling, so they never change).

The GPU host-side files that pull in glibc's bits/types/struct_FILE.h are
built with --system-libs against glibc's own headers, where crtl's stdio.c
is not compiled in, so the shared tag does not collide there.

## Result

systemd census tail: the 72 fmem units and 4 fd units move on to their next
error. Of the 93 failing units, 8 now compile (with --threadsafe, as the
census runs). Row c_fdtag26.
