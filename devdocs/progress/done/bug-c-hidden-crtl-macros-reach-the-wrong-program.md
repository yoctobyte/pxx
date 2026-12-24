---
summary: "hiding an implementation's macros broke programs that include stdio.c or define NULL"
type: bug
prio: 50
track: C
---

# hiding an implementation's macros broke programs that include stdio.c or define NULL

**Status: fixed 2026-12-24 (dupwt).** Two faults since c26bedd0e0. A program that includes a crtl source as text
(`#include "stdio.c"`) lost the stdio.h macros; nothing is hidden for it now. A
header's `#ifndef NULL` definition replaced the program's own `0L` when the header
was included later; a guarded definition gives way to the program's. A header
reached as `lib/crtl/include/x.h` and by its absolute path is one header.
Reported by the seven session, run 20.
