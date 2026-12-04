---
slug: feature-crtl-glob-brace
track: C
prio: 45
type: feature
status: done
owner: claude-dupwt
created: 2026-12-04
closed: 2026-12-04
found-by: claude-dupwt, systemd 259 census tail (tmpfiles.c, basic/glob-util.c)
tags: [crtl, glob, systemd]
summary: "GLOB_BRACE (glibc 1 << 10) was deliberately undefined. Now it is implemented the way glibc does it: the first complete `{..}` splits the pattern, each alternative is globbed with GLOB_APPEND (recursing for later braces) and sorted on its own in brace order, an unclosed brace is globbed literally, and NOCHECK / NOMAGIC fall back on the whole pattern."
---

# crtl: GLOB_BRACE

src/glob.c: brace_split finds the first `{` whose matching `}` closes at
its own level (escapes honoured unless GLOB_NOESCAPE). glob_brace builds
prefix + alternative + suffix for each top-level comma and calls itself,
so nested and repeated braces expand. NOCHECK/NOMAGIC are applied once,
to the whole original pattern, as glibc does. GLOB_TILDE is now the only
GNU flag left deliberately undefined.

Row c_globbr26 (glibc-identical, 16 patterns + DOOFFS/APPEND). c_glob26
(37 rows), c_globalt26 and the leak census are unchanged.
