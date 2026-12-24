---
summary: "i386 objects: variables overlapped after a global `absolute`; with sysutils a crash at start-up"
type: bug
prio: 80
track: A
---

# i386 objects: variables overlapped after a global `absolute`; with sysutils a crash at start-up

**Status: fixed 2026-12-25 (dupwt).** An i386 object leaves out
the .bss bytes of a runtime global nothing refers to. An overlay such as `xm: TM absolute r.m` has no reference of its own when the
program uses `r`, so the bytes under it were cut out of `r`. Only the variable that owns the storage may give it up now, and a C
initialiser that names an overlay counts as a use of the storage. Reported by the seven session, run 37.
