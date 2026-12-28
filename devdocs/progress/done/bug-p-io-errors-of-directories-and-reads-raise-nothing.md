---
summary: "MkDir, RmDir, ChDir and Read raised nothing"
type: bug
prio: 45
track: P
---

# MkDir, RmDir, ChDir and Read raised nothing

**Status: fixed 2026-12-28 (dupwt).** They are checked under {$I+}; a file open for the other direction gives 104 or 105; the texts are those of fpc.
